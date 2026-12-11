#pragma once

#include <cstring>
#include <istream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "lexer.h"
#include "parser.h"
#include "validator.h"
#include "optimizer.h"
#include "encoder.h"

namespace anvil::s
{

    //     Assembler assembler;
    //     assembler.settings().profile = profile::SECCOMP;
    //s
    //     if (assembler.assemble("ld [4]\nret #0\n")) {
    //         use(assembler.program());
    //     }
    //     else {
    //         for (const auto& entry : assembler.logs()) { ... }
    //     }
    //
    // The logs of every stage end up in logs(), in the order they were found.
    class Assembler : public BaseObj {

        public:
            // the stages, in order
            enum class stage : uint8_t {
                lex,
                parse,
                validate,
                optimize,
                encode
            };

            enum class opt_level : uint8_t {
                O0,   // the program is encoded as written
                O1    // the optimizer runs until nothing changes
            };

            // everything that can be tweaked
            struct config {
                profile   so_profile         = profile::SOCKET_FILTER;  // the rules the program is validated against
                opt_level optimization       = opt_level::O0;
                stage     stop_after         = stage::encode;   // stop after this stage, e.g. parse to only get the AST
                bool      validate           = true;            // false skips the validator, only for programs that were validated already
                bool      warnings           = true;            // false drops the warnings from the logs
                bool      warnings_as_errors = false;           // a warning fails the assembly
            };

            Assembler() noexcept = default;

            explicit Assembler(const config& cfg) noexcept : m_config(cfg) {}

            config& settings() noexcept {
                return m_config;
            }

            const config& settings() const noexcept {
                return m_config;
            }

            // assembles the program in the string, returns true if there is no error
            bool assemble(std::string_view text) noexcept {
                reset();
                m_text.assign(text.data(), text.size());
                return run();
            }

            // assembles the program read from the stream until its end
            bool assemble(std::istream& in) noexcept {
                reset();
                m_text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
                return run();
            }

            // the encoded program, empty unless the last assembly reached the encoder without errors
            const std::vector<sock_filter>& program() const noexcept {
                return m_program;
            }

            // the program as bytes, the 8 byte instructions one after the other in the byte order of this machine,
            // what the kernel expects for SO_ATTACH_FILTER
            std::vector<unsigned char> bytes() const noexcept {
                std::vector<unsigned char> raw(m_program.size() * sizeof(sock_filter));

                if (!raw.empty()) {
                    std::memcpy(raw.data(), m_program.data(), raw.size());
                }

                return raw;
            }

            // the AST of the last assembly, after the optimizer if it ran. Only complete if the parser had no errors.
            const instructions_t& instructions() const noexcept {
                return m_ins;
            }

            const symtab_t& symtab() const noexcept {
                return m_symtab;
            }

            // the source of the last assembly, what the positions of the logs point into
            const std::string& text() const noexcept {
                return m_text;
            }

        protected:
            config                  m_config;
            std::string             m_text;
            instructions_t          m_ins;
            symtab_t                m_symtab;
            std::vector<sock_filter> m_program;

            // forgets the last assembly, the settings stay
            void reset() noexcept {
                m_logs.clear();
                m_text.clear();
                m_ins.clear();
                m_symtab.clear();
                m_program.clear();
            }

            bool run() noexcept {
                // the lexer reports nothing for an empty source
                if (m_text.empty()) {
                    add(log_type::ERROR, token_pos{0, 0}, "the program is empty");
                    return false;
                }

                // 1. lexer
                source src{m_text.data(), m_text.size()};
                Lexer lexer(src);

                lexer.tokenize();
                collect(lexer.logs());

                if (!lexer.ok() || m_config.stop_after == stage::lex) {
                    return ok();
                }

                // 2. parser: syntax and labels
                Parser parser(lexer.tokens());

                parser.parse();
                collect(parser.logs());

                m_ins = parser.instructions();
                m_symtab = parser.symtab();

                if (!parser.ok() || m_config.stop_after == stage::parse) {
                    return ok();
                }

                // 3. validator: ranges, jumps, scratch memory and the rules of the profile
                if (m_config.validate) {
                    Validator validator(m_ins, m_symtab, m_config.so_profile);

                    validator.validate();
                    collect(validator.logs());

                    if (!validator.ok()) {
                        return ok();
                    }
                }

                if (m_config.stop_after == stage::validate) {
                    return ok();
                }

                // 4. optimizer
                if (m_config.optimization != opt_level::O0) {
                    Optimizer optimizer(m_ins, m_symtab, Optimizer::level::O1);

                    optimizer.optimize();
                    collect(optimizer.logs());

                    if (!optimizer.ok()) {
                        return ok();
                    }
                }

                if (m_config.stop_after == stage::optimize) {
                    return ok();
                }

                // 5. encoder
                Encoder encoder(m_ins, m_symtab);

                m_program = encoder.encode();
                collect(encoder.logs());

                return ok();
            }

            // takes over the logs of a stage
            void collect(const logs_t& logs) noexcept {
                for (const auto& entry : logs) {
                    add(entry.type, entry.pos, entry.msg);
                }
            }

            // applies the settings about warnings
            void add(log_type type, const token_pos& pos, const std::string& msg) noexcept {
                if (type == log_type::OK) {
                    return;
                }

                if (type == log_type::WARNING) {
                    if (!m_config.warnings) {
                        return;
                    }

                    if (m_config.warnings_as_errors) {
                        type = log_type::ERROR;
                    }
                }

                report(msg, pos, type);
            }
    };

} // namespace anvil::s
