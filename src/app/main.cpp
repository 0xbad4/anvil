#include <string>
#include <vector>

#include "anvil/asm/lexer.h"
#include "anvil/asm/parser.h"
#include "anvil/asm/validator.h"
#include "anvil/asm/encoder.h"
#include "anvil/asm/optimizer.h"

#include "ansi.h"
#include "diagnostics.h"
#include "options.h"
#include "output.h"
#include "utils.h"

namespace cli = anvil::cli;
namespace s   = anvil::s;

int main(int argc, char** argv) {
    cli::options opt;

    switch (cli::parse_args(argc, argv, opt)) {
        case cli::parse_result::quit:
            return 0;

        case cli::parse_result::fail:
            return 2;

        case cli::parse_result::run:
            break;
    }

    if (opt.input.empty()) {
        cli::utils::err("anvil: no input file, try --help\n");
        return 2;
    }

    std::string text;
    std::string error;

    if (!cli::utils::read_text(opt.input, text, error)) {
        cli::utils::err("anvil: " + error + "\n");
        return 2;
    }

    const std::string file = opt.input == "-" ? "<stdin>" : opt.input;
    const bool color = cli::ansi::enabled(stderr);

    // the lexer reports nothing for an empty source
    if (text.empty()) {
        cli::utils::err(file + ": error: the program is empty\n");
        return 1;
    }

    // 1. lexer
    s::source source{text.data(), text.size()};
    s::Lexer lexer(source);

    lexer.tokenize();
    cli::diagnostics::print(lexer.logs(), file, text, color, opt.quiet);

    if (!lexer.ok()) {
        return 1;
    }

    // 2. parser: syntax and labels
    s::Parser parser(lexer.tokens());

    parser.parse();
    cli::diagnostics::print(parser.logs(), file, text, color, opt.quiet);

    if (!parser.ok()) {
        return 1;
    }

    // 3. validator: ranges, jumps, scratch memory and the rules of the chosen profile
    s::Validator validator(parser.instructions(), parser.symtab(), opt.profile);

    validator.validate();
    cli::diagnostics::print(validator.logs(), file, text, color, opt.quiet);

    if (!validator.ok()) {
        return 1;
    }

    if (opt.check) {
        return 0;
    }

    // 4. optimizer: works on its own copy of the program
    s::instructions_t instructions = parser.instructions();
    s::symtab_t       symtab       = parser.symtab();

    if (opt.level > 0) {
        s::Optimizer optimizer(instructions, symtab, s::Optimizer::level::O1);

        optimizer.optimize();
        cli::diagnostics::print(optimizer.logs(), file, text, color, opt.quiet);

        if (!optimizer.ok()) {
            return 1;
        }
    }

    // 5. encoder
    s::Encoder encoder(instructions, symtab);
    const std::vector<s::sock_filter> program = encoder.encode();

    cli::diagnostics::print(encoder.logs(), file, text, color, opt.quiet);

    if (!encoder.ok()) {
        return 1;
    }

    // 6. output
    const bool to_file = !opt.output.empty();

    if (to_file && !cli::output::write_raw(opt.output, program, error)) {
        cli::utils::err("anvil: " + error + "\n");
        return 2;
    }

    if (opt.array) {
        cli::utils::out(cli::output::c_array(program));
    }

    if (opt.hex) {
        cli::utils::out(cli::output::hex_dump(program));
    }

    // nothing asked for: the bpf_asm format, so the output can be diffed against bpf_asm
    if (!to_file && !opt.array && !opt.hex) {
        cli::utils::out(cli::output::bpf_asm(program));
    }

    return 0;
}
