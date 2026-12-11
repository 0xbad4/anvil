#include <string>
#include <vector>

#include "anvil/anvil"

#include "ansi.h"
#include "diagnostics.h"
#include "options.h"
#include "output.h"
#include "utils.h"

namespace cli = anvil::cli;

int main(int argc, char** argv) {
    cli::options opt;
    const std::string program_name = argv[0];

    switch (cli::parse_args(argc, argv, opt)) {
        case cli::parse_result::quit:
            return 0;

        case cli::parse_result::fail:
            return 2;

        case cli::parse_result::run:
            break;
    }

    if (opt.input.empty()) {
        cli::utils::err(program_name + ": no input file, try --help\n");
        return 2;
    }

    std::string text;
    std::string error;

    if (!cli::utils::read_text(opt.input, text, error)) {
        cli::utils::err(program_name + ": " + error + "\n");
        return 2;
    }

    const std::string file = opt.input == "-" ? "<stdin>" : opt.input;
    const bool color = cli::ansi::enabled(stderr);

    anvil_asm assembler;
    assembler.settings().so_profile = opt.profile;
    assembler.settings().optimization = opt.level > 0 ? anvil_asm::opt_level::O1 : anvil_asm::opt_level::O0;
    assembler.settings().warnings = !opt.quiet;

    if (opt.check) {
        assembler.settings().stop_after = anvil_asm::stage::validate;
    }

    assembler.assemble(text);
    cli::diagnostics::print(assembler.logs(), file, text, color, opt.quiet);

    if (!assembler.ok()) {
        return 1;
    }

    if (opt.check) {
        return 0;
    }

    const std::vector<anvil::s::sock_filter>& program = assembler.program();

    // 6. output
    const bool to_file = !opt.output.empty();

    if (to_file && !cli::output::write_raw(opt.output, program, error)) {
        cli::utils::err(program_name + ": " + error + "\n");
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
