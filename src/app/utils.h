#pragma once

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace anvil::cli::utils
{

    inline void out(const std::string& text) {
        std::fwrite(text.data(), 1, text.size(), stdout);
    }

    inline void err(const std::string& text) {
        std::fwrite(text.data(), 1, text.size(), stderr);
    }

    // lower case hex, zero padded to 'width' digits
    inline std::string hex(uint64_t value, std::size_t width) {
        static const char digits[] = "0123456789abcdef";
        std::string text;

        do {
            text.insert(text.begin(), digits[value & 0xf]);
            value >>= 4;
        } while (value != 0);

        while (text.size() < width) {
            text.insert(text.begin(), '0');
        }

        return text;
    }

    inline std::string spaces(std::size_t count) {
        return std::string(count, ' ');
    }

    // the text of line 'line' (0-based) without its line break, empty if there is no such line
    inline std::string line_of(const std::string& text, std::size_t line) {
        std::size_t start = 0;

        for (std::size_t i = 0; i < line; ++i) {
            const std::size_t newline = text.find('\n', start);

            if (newline == std::string::npos) {
                return "";
            }

            start = newline + 1;
        }

        const std::size_t end = text.find('\n', start);
        std::string result = text.substr(start, end == std::string::npos ? std::string::npos : end - start);

        if (!result.empty() && result.back() == '\r') {
            result.pop_back();
        }

        return result;
    }

    // reads a whole file, '-' is stdin. On failure 'error' says why.
    inline bool read_text(const std::string& path, std::string& text, std::string& error) {
        if (path == "-") {
            text.assign(std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>());
            return true;
        }

        std::ifstream file(path, std::ios::binary);

        if (!file) {
            error = "cannot open '" + path + "'";
            return false;
        }

        text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        return true;
    }

    // writes the bytes as they are, no header
    inline bool write_binary(const std::string& path, const void* data, std::size_t size, std::string& error) {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);

        if (!file) {
            error = "cannot write '" + path + "'";
            return false;
        }

        file.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
        file.flush();

        if (!file) {
            error = "error while writing '" + path + "'";
            return false;
        }

        return true;
    }

} // namespace anvil::cli::utils
