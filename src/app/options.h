#pragma once

#include <string>

#include "utils.h"
#include "anvil/asm/validator.h"

namespace anvil::cli
{

    inline constexpr const char* VERSION = "1.0.0";

    struct options {
        std::string           input;                    // file, or '-' for stdin
        std::string           output;                   // -o
        bool                  array   = false;          // -r
        bool                  hex     = false;          // -h
        bool                  check   = false;          // -c
        bool                  quiet   = false;          // -q
        int                   level   = 0;              // -s
        s::profile profile = s::profile::SOCKET_FILTER; // -p
    };

    enum class parse_result {
        run,
        quit,   // --help or --version, nothing to assemble
        fail
    };

    inline void print_usage() {
        utils::out(std::string("anvil ") + VERSION + ": classic BPF (cBPF) assembler\n" + R"(
usage: anvil [options] <file>
       anvil [options] -          read the program from stdin

output (with none of -o, -r, -h the bpf_asm format is printed: "N,code jt jf k,..."):
  -o <file>     write the program as is to <file>: raw 8 byte instructions, no header
  -r            print the program as a C array of struct sock_filter
  -h            print a hex dump of the program

options:
  -s <level>    optimization level: 0 leaves the program untouched (default), 1 optimizes it
  -p <profile>  rules the program is validated against (also --p, --profile):
                    soc   socket filter (default)
                    sec   seccomp
  -c            only check the program, write nothing
  -q            do not print warnings
      --version print the version
      --help    print this help

exit status: 0 success, 1 the program has errors, 2 bad usage or a file could not be read or written
)");
    }

    inline bool parse_level(const std::string& text, int& level) {
        std::string digits = text;

        // O0 and O1 are accepted as well
        if (!digits.empty() && (digits[0] == 'O' || digits[0] == 'o')) {
            digits.erase(0, 1);
        }

        if (digits == "0") {
            level = 0;
            return true;
        }

        if (digits == "1") {
            level = 1;
            return true;
        }

        utils::err("anvil: invalid optimization level '" + text + "', use 0 or 1\n");
        return false;
    }

    inline bool parse_profile(const std::string& text, s::profile& profile) {
        if (text == "soc" || text == "socket") {
            profile = s::profile::SOCKET_FILTER;
            return true;
        }

        if (text == "sec" || text == "seccomp") {
            profile = s::profile::SECCOMP;
            return true;
        }

        utils::err("anvil: invalid profile '" + text + "', use soc or sec\n");
        return false;
    }

    inline parse_result parse_args(int argc, char** argv, options& opt) {
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];

            // the value of an option that takes one
            auto value = [&](std::string& out) -> bool {
                if (i + 1 >= argc) {
                    utils::err("anvil: option '" + arg + "' needs a value, try --help\n");
                    return false;
                }

                out = argv[++i];
                return true;
            };

            std::string text;

            if (arg == "--help") {
                print_usage();
                return parse_result::quit;
            }

            else if (arg == "--version") {
                utils::out(std::string("anvil ") + VERSION + "\n");
                return parse_result::quit;
            }

            else if (arg == "-o" || arg == "--output") {
                if (!value(opt.output)) {
                    return parse_result::fail;
                }
            }

            else if (arg == "-r" || arg == "--array") {
                opt.array = true;
            }

            else if (arg == "-h" || arg == "--hex") {
                opt.hex = true;
            }

            else if (arg == "-s" || arg == "--opt") {
                if (!value(text) || !parse_level(text, opt.level)) {
                    return parse_result::fail;
                }
            }

            else if (arg == "-p" || arg == "--p" || arg == "--profile") {
                if (!value(text) || !parse_profile(text, opt.profile)) {
                    return parse_result::fail;
                }
            }

            else if (arg == "-c" || arg == "--check") {
                opt.check = true;
            }

            else if (arg == "-q" || arg == "--quiet") {
                opt.quiet = true;
            }

            else if (arg == "-" || arg[0] != '-') {
                if (!opt.input.empty()) {
                    utils::err("anvil: only one input file is accepted, try --help\n");
                    return parse_result::fail;
                }

                opt.input = arg;
            }

            else {
                utils::err("anvil: unknown option '" + arg + "', try --help\n");
                return parse_result::fail;
            }
        }

        return parse_result::run;
    }

} // namespace anvil::cli
