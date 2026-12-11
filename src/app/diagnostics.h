#pragma once

#include <string>

#include "ansi.h"
#include "utils.h"
#include "anvil/anvil"

namespace anvil::cli::diagnostics
{
    namespace s = anvil::s;

    // file:line:col: error: message, then the source line and a caret under the column
    inline void print(const s::logs_t& logs, const std::string& file, const std::string& text, bool color, bool quiet) {
        const std::string error_style = std::string(ansi::BOLD) + ansi::RED;
        const std::string warning_style = std::string(ansi::BOLD) + ansi::YELLOW;

        for (const auto& entry : logs) {
            if (entry.type == s::log_type::OK) {
                continue;
            }

            const bool is_error = entry.type == s::log_type::ERROR;

            if (!is_error && quiet) {
                continue;
            }

            const std::string& style = is_error ? error_style : warning_style;
            const std::string label = ansi::paint(is_error ? "error" : "warning", style, color);
            const std::size_t line = entry.pos.line;
            const std::size_t col = entry.pos.col;

            // a log without a position (column 0) is about the whole program
            if (col == 0) {
                utils::err(ansi::paint(file, ansi::BOLD, color) + ": " + label + ": " + entry.msg + "\n");
                continue;
            }

            const std::string where = file + ":" + std::to_string(line + 1) + ":" + std::to_string(col);
            const std::string number = std::to_string(line + 1);

            utils::err(ansi::paint(where, ansi::BOLD, color) + ": " + label + ": " + entry.msg + "\n");
            utils::err(" " + ansi::paint(number, ansi::BLUE, color) + " " + ansi::paint("|", ansi::BLUE, color) + " " + utils::line_of(text, line) + "\n");
            utils::err(" " + utils::spaces(number.size()) + " " + ansi::paint("|", ansi::BLUE, color) + " " + utils::spaces(col - 1) + ansi::paint("^", style, color) + "\n");
        }
    }

} // namespace anvil::cli::diagnostics
