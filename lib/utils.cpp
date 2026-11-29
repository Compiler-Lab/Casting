#include "utils.h"
#include "backend/backend.h"
#include "diagnostic.h"
#include <iostream>
#include <string>
#include <string_view>

void cli_usage(int status) {
    std::cerr << "Casting --backend <legacy|ir> [ -o <path> ] <file>\n";
    std::exit(status);
}

CliOptions parse_args(int argc, char** argv) {
    if (argc < 2) {
        cli_usage(1);
    }

    CliOptions opts;
    for (int num_agrs = 1; num_agrs < argc; num_agrs++) {
        std::string_view arg = argv[num_agrs];

        if (arg == "--help") {
            cli_usage(0);
        }

        if (arg == "-o") {
            if (num_agrs + 1 >= argc) {
                cli_usage(2);
            }
            opts.output_path = std::string(argv[++num_agrs]);
            continue;
        }

        if (arg.starts_with("-o")) {
            opts.output_path = std::string(arg.substr(2));
            continue;
        }

        if (arg == "--backend") {

            if (num_agrs + 1 >= argc) {
                cli_usage(2);
            }

            std::string_view val = argv[++num_agrs];

            if (val == "legacy") {
                opts.backend.kind = BackendKind::Legacy;
            } else if (val == "ir") {
                opts.backend.kind = BackendKind::CastingIR;
            } else {
                diagnostic::fatal("unknown backend: " + std::string(val));
            }
            continue;
        }

        if (arg.starts_with("-") && arg != "-") {
            diagnostic::fatal("unknown argument:" + std::string(arg));
        }

        opts.input_path = std::string(arg);
    }

    if (opts.input_path.empty()) {
        diagnostic::fatal("no input files");
    }

    return opts;
}
