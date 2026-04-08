#include <iostream>
#include <string>
#include <optional>

#include <boost/program_options.hpp>

#include <Common/KeyringUtils.h>
#include <Common/Exception.h>

/// Entry point registered in programs/main.cpp
int mainEntryClickHouseKeyringFetch(int argc, char ** argv)
{
    namespace po = boost::program_options;

    po::options_description desc("Fetch a secret from the Linux kernel keyring.\n"
                                 "Usage: clickhouse keyring-fetch [options] <key-description>\n\n"
                                 "Allowed options");
    desc.add_options()
        ("help,h",    "print this help message")
        ("key,k",     po::value<std::string>(), "description of the 'user' key to fetch")
        ("quiet,q",   "suppress error messages, exit with code 1 if key not found")
    ;

    po::positional_options_description pos;
    pos.add("key", 1);

    po::variables_map vm;
    try
    {
        po::store(po::command_line_parser(argc, argv).options(desc).positional(pos).run(), vm);
        po::notify(vm);
    }
    catch (const po::error & e)
    {
        std::cerr << "Error: " << e.what() << "\n\n" << desc << "\n";
        return 2;
    }

    if (vm.contains("help") || !vm.contains("key"))
    {
        std::cout << desc << "\n";
        std::cout << "Examples:\n"
                     "  # Add a key (in bash, as the process owner):\n"
                     "  keyctl add user my_db_password 's3cr3t' @s\n\n"
                     "  # Fetch it:\n"
                     "  clickhouse keyring-fetch my_db_password\n\n"
                     "  # Use in ClickHouse config:\n"
                     "  <password from_keyring=\"my_db_password\"/>\n\n";
        return vm.contains("help") ? 0 : 1;
    }

    const std::string & key_desc = vm["key"].as<std::string>();
    bool quiet = vm.contains("quiet");

    try
    {
        std::optional<std::string> secret = DB::fetchFromKeyring(key_desc);
        if (!secret.has_value())
        {
            if (!quiet)
                std::cerr << "Key not found in keyring: " << key_desc << "\n";
            return 1;
        }

        std::cout << *secret;
        return 0;
    }
    catch (const DB::Exception & e)
    {
        if (!quiet)
            std::cerr << "Error: " << e.message() << "\n";
        return 2;
    }
}
