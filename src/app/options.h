#pragma once

#include <string>

#include "utils.h"
#include "anvil/anvil"

namespace anvil::cli
{

    inline constexpr const char* VERSION = __ANVIL_VERSION__;

    struct options {
        std::string           input;                    // file, or '-' for stdin
        std::string           output;                   // -o
        bool                  array   = false;          // -r
        bool                  hex     = false;          // -h
        bool                  check   = false;          // -c
        bool                  quiet   = false;          // -q
        int                   level   = 0;              // -s
        anvil::s::profile profile = anvil::s::profile::SOCKET_FILTER; // -p
    };

    enum class parse_result {
        run,
        quit,   // --help or --version, nothing to assemble
        fail
    };

    inline void print_usage(const std::string& program_name) {
        utils::out(std::string(program_name) + " " + VERSION + ": classic BPF (cBPF) assembler\n" + R"(
usage: )" + program_name + R"( [options] <file>
       )" + program_name + R"( [options] -          read the program from stdin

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

    inline bool parse_level(const std::string& text, int& level, const std::string& program_name) {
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

        utils::err(program_name + ": invalid optimization level '" + text + "', use 0 or 1\n");
        return false;
    }

    inline bool parse_profile(const std::string& text, anvil::s::profile& profile, const std::string& program_name) {
        if (text == "soc" || text == "socket") {
            profile = anvil::s::profile::SOCKET_FILTER;
            return true;
        }

        if (text == "sec" || text == "seccomp") {
            profile = anvil::s::profile::SECCOMP;
            return true;
        }

        utils::err(program_name + ": invalid profile '" + text + "', use soc or sec\n");
        return false;
    }

    inline parse_result parse_args(int argc, char** argv, options& opt) {
        const std::string program_name = argv[0];

        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];

            // the value of an option that takes one
            auto value = [&](std::string& out) -> bool {
                if (i + 1 >= argc) {
                    utils::err(program_name + ": option '" + arg + "' needs a value, try --help\n");
                    return false;
                }

                out = argv[++i];
                return true;
            };

            std::string text;

            if (arg == "--help") {
                print_usage(program_name);
                return parse_result::quit;
            }

            else if (arg == "--version") {
                utils::out(program_name + " " + VERSION + "\n");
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
                if (!value(text) || !parse_level(text, opt.level, program_name)) {
                    return parse_result::fail;
                }
            }

            else if (arg == "-p" || arg == "--p" || arg == "--profile") {
                if (!value(text) || !parse_profile(text, opt.profile, program_name)) {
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
                    utils::err(program_name + ": only one input file is accepted, try --help\n");
                    return parse_result::fail;
                }

                opt.input = arg;
            }

            else {
                utils::err(program_name + ": unknown option '" + arg + "', try --help\n");
                return parse_result::fail;
            }
        }

        return parse_result::run;
    }

} // namespace anvil::cli
