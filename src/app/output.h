#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "utils.h"
#include "anvil/anvil"

namespace anvil::cli::output
{
    namespace s = anvil::s;

    // the bpf_asm format: "N,code jt jf k,code jt jf k,..."
    inline std::string bpf_asm(const std::vector<s::sock_filter>& program) {
        std::string text = std::to_string(program.size()) + ",";

        for (std::size_t i = 0; i < program.size(); ++i) {
            const s::sock_filter& f = program[i];

            text += std::to_string(f.code) + " " + std::to_string(f.jt) + " " + std::to_string(f.jf) + " " + std::to_string(f.k);

            if (i + 1 < program.size()) {
                text += ",";
            }
        }

        return text + "\n";
    }

    // a C array of struct sock_filter, the elements look like the ones of bpf_asm -c
    inline std::string c_array(const std::vector<s::sock_filter>& program) {
        std::string text = "struct sock_filter filter[] = {\n";

        for (const auto& f : program) {
            text += "    { 0x" + utils::hex(f.code, 2) + ", " + std::to_string(f.jt) + ", " + std::to_string(f.jf) + ", 0x" + utils::hex(f.k, 8) + " },\n";
        }

        return text + "};\n";
    }

    // the layout of 'hexdump -C': offset, 16 bytes, then the printable characters
    inline std::string hex_dump(const std::vector<s::sock_filter>& program) {
        const unsigned char* bytes = reinterpret_cast<const unsigned char*>(program.data());
        const std::size_t size = program.size() * sizeof(s::sock_filter);
        std::string text;

        for (std::size_t offset = 0; offset < size; offset += 16) {
            const std::size_t count = std::min<std::size_t>(16, size - offset);
            std::string hex;
            std::string ascii;

            for (std::size_t i = 0; i < 16; ++i) {
                if (i < count) {
                    const unsigned char byte = bytes[offset + i];

                    hex += utils::hex(byte, 2) + " ";

                    if (byte >= 0x20 && byte < 0x7f) {
                        ascii += static_cast<char>(byte);
                    }
                    else {
                        ascii += '.';
                    }
                }
                else {
                    hex += "   ";
                }

                // a gap between the two halves
                if (i == 7) {
                    hex += " ";
                }
            }

            text += utils::hex(offset, 8) + "  " + hex + " |" + ascii + "|\n";
        }

        return text + utils::hex(size, 8) + "\n";
    }

    // the program as is: the 8 byte instructions one after the other, no header
    inline bool write_raw(const std::string& path, const std::vector<s::sock_filter>& program, std::string& error) {
        return utils::write_binary(path, program.data(), program.size() * sizeof(s::sock_filter), error);
    }

} // namespace anvil::cli::output
