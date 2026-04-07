#pragma once

#include <string>
#include <optional>

namespace DB
{

/// Fetch a secret stored in the Linux kernel keyring under the "user" keytype.
///
/// The caller must have previously added the key via:
///   keyctl add user <description> <payload> @s
///
/// Returns the key payload on success, std::nullopt when the key does not exist.
/// Throws DB::Exception on other errors (permission denied, key corrupted, etc.).
///
/// Available only on Linux (OS_LINUX).  On other platforms the function is not
/// declared to force a compile-time error if someone accidentally uses it.
std::optional<std::string> fetchFromKeyring(const std::string & description);

}
