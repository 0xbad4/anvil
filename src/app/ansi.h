#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>

#include <unistd.h>

namespace anvil::cli::ansi
{

    inline constexpr const char* RESET  = "\033[0m";
    inline constexpr const char* BOLD   = "\033[1m";
    inline constexpr const char* DIM    = "\033[2m";
    inline constexpr const char* RED    = "\033[31m";
    inline constexpr const char* GREEN  = "\033[32m";
    inline constexpr const char* YELLOW = "\033[33m";
    inline constexpr const char* BLUE   = "\033[34m";
    inline constexpr const char* CYAN   = "\033[36m";

    // colors only when the stream is a terminal, https://no-color.org is respected
    inline bool enabled(FILE* stream) {
        if (!isatty(fileno(stream))) {
            return false;
        }

        if (std::getenv("NO_COLOR") != nullptr) {
            return false;
        }

        const char* term = std::getenv("TERM");

        return term == nullptr || std::string(term) != "dumb";
    }

    // wraps the text in the codes, or returns it untouched when colors are off
    inline std::string paint(const std::string& text, const std::string& codes, bool on) {
        if (!on) {
            return text;
        }

        return codes + text + RESET;
    }

} // namespace anvil::cli::ansi