set (CLICKHOUSE_KEYRING_FETCH_SOURCES KeyringFetch.cpp)

set (CLICKHOUSE_KEYRING_FETCH_LINK
    PRIVATE
        boost::program_options
        clickhouse_common_io
)

clickhouse_program_add(keyring-fetch)
