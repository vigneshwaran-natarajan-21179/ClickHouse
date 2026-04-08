#!/usr/bin/env bash
# Tags: no-fasttest, no-parallel
# Test that from_keyring config substitution works via the Linux kernel keyring.
# Skipped automatically on systems where keyctl(1) is not available.

CURDIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
# shellcheck source=../shell_config.sh
. "$CURDIR"/../shell_config.sh

# keyctl is required; skip gracefully if not available
if ! command -v keyctl &>/dev/null; then
    echo "keyctl not found – skipping test"
    exit 0
fi

# Only the Linux kernel keyring syscall works here
if [[ "$(uname -s)" != "Linux" ]]; then
    echo "Not Linux – skipping test"
    exit 0
fi

DESCRIPTION="clickhouse_test_keyring_$$"

cleanup() {
    # Best-effort removal of the test key
    keyctl search @s user "${DESCRIPTION}" 2>/dev/null | xargs -r keyctl revoke 2>/dev/null || true
}
trap cleanup EXIT

# Add a secret to the session keyring
SECRET="super_s3cr3t_value"
keyctl add user "${DESCRIPTION}" "${SECRET}" @s >/dev/null

# 1) Test the standalone binary
FETCHED=$(${CLICKHOUSE_BINARY} keyring-fetch "${DESCRIPTION}" 2>&1)
echo "keyring-fetch result: ${FETCHED}"

# 2) Test that a missing key exits with code 1
${CLICKHOUSE_BINARY} keyring-fetch "clickhouse_test_nonexistent_key_$$" >/dev/null 2>&1
echo "missing key exit code: $?"

# 3) Test config substitution: write a temp config with from_keyring and use
#    clickhouse-extract-from-config to resolve it.
TMPDIR_TEST=$(mktemp -d)
CONFIG_FILE="${TMPDIR_TEST}/keyring_test_config.xml"
cat >"${CONFIG_FILE}" <<EOF
<clickhouse>
    <test>
        <secret from_keyring="${DESCRIPTION}" />
    </test>
</clickhouse>
EOF

EXTRACTED=$(${CLICKHOUSE_BINARY} extract-from-config --config="${CONFIG_FILE}" --key="test.secret" 2>&1)
echo "extract-from-config result: ${EXTRACTED}"

rm -rf "${TMPDIR_TEST}"
