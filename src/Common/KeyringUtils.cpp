#include "config.h"

#include <Common/KeyringUtils.h>
#include <Common/Exception.h>

#if defined(OS_LINUX)

#include <sys/syscall.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <cstdint>
#include <vector>

namespace DB
{

namespace ErrorCodes
{
    extern const int LOGICAL_ERROR;
}

namespace
{

/// Raw kernel keyctl constants — matches <linux/keyctl.h>.
/// We avoid depending on libkeyutils; the syscall interface is stable ABI.
static constexpr int KEYCTL_READ = 11; ///< read the payload of a key

/// Calls request_key(2): searches for a "user" key with the given description in the
/// current session / user keyrings and, if found, returns its serial.
/// Returns -1 and sets errno when not found (ENOKEY) or on error.
static long requestUserKey(const std::string & description)
{
    // request_key(type, description, callout_info, dest_keyring)
    // callout_info = NULL means "do not call any instantiation helper"
    return ::syscall(
        SYS_request_key,
        "user",
        description.c_str(),
        nullptr,              // callout_info
        0);                   // dest_keyring (KEY_SPEC_THREAD_KEYRING=0 is valid here)
}

/// Read the payload of the key identified by serial into a string.
static std::string readKey(long key_serial)
{
    // First call with buffer=NULL to query the required size.
    long ret = ::syscall(SYS_keyctl, KEYCTL_READ, (uint32_t)key_serial, nullptr, 0);
    if (ret < 0)
        throw Exception(
            ErrorCodes::LOGICAL_ERROR,
            "keyctl(KEYCTL_READ) query failed for key {}: {}",
            key_serial,
            strerror(errno));  // NOLINT(concurrency-mt-unsafe)

    std::vector<char> buf(static_cast<std::size_t>(ret), '\0');

    long read_ret = ::syscall(SYS_keyctl, KEYCTL_READ, (uint32_t)key_serial, buf.data(), buf.size());
    if (read_ret < 0)
        throw Exception(
            ErrorCodes::LOGICAL_ERROR,
            "keyctl(KEYCTL_READ) read failed for key {}: {}",
            key_serial,
            strerror(errno));  // NOLINT(concurrency-mt-unsafe)

    // Truncate to actually-written bytes (may be less than requested if key shrank).
    return std::string(buf.data(), static_cast<std::size_t>(std::min(read_ret, ret)));
}

} // anonymous namespace

std::optional<std::string> fetchFromKeyring(const std::string & description)
{
    long serial = requestUserKey(description);
    if (serial < 0)
    {
        if (errno == ENOKEY || errno == EKEYREVOKED || errno == EKEYEXPIRED)
            return std::nullopt;

        throw Exception(
            ErrorCodes::LOGICAL_ERROR,
            "request_key(\"user\", \"{}\") failed: {}",
            description,
            strerror(errno));  // NOLINT(concurrency-mt-unsafe)
    }

    return readKey(serial);
}

} // namespace DB

#else  // not OS_LINUX

namespace DB
{

namespace ErrorCodes
{
    extern const int LOGICAL_ERROR;
}

std::optional<std::string> fetchFromKeyring(const std::string &)
{
    throw Exception(
        ErrorCodes::LOGICAL_ERROR,
        "from_keyring substitution is only supported on Linux");
}

} // namespace DB

#endif
