#include <cstddef>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include <fmt/color.h>
#include <fmt/core.h>

#include "anvil/asm/lexer.h"
#include "anvil/asm/parser.h"
#include "anvil/asm/encoder.h"
#include "test_util.h"

namespace s = anvil::s;
namespace t = anvil_test;

// one encoded instruction as text: "code jt jf k", the order bpf_asm prints them in
static std::string show(const s::sock_filter& f) {
    return fmt::format("{} {} {} {}", f.code, static_cast<unsigned>(f.jt), static_cast<unsigned>(f.jf), f.k);
}

struct assembled {
    bool                     lexed = false;
    s::logs_t                lex_logs;
    s::logs_t                parse_logs;
    std::vector<std::string> program;     // encoded, as text
    s::logs_t                enc_logs;
    bool                     enc_ok = false;
    std::size_t              enc_errc = 0;
};

static assembled assemble(const std::string& text) {
    assembled out;

    s::source src{text.data(), text.size()};
    s::Lexer  lexer(src);

    if (!lexer.tokenize()) {
        out.lex_logs = lexer.logs();
        return out;
    }
    out.lexed = true;

    s::Parser parser(lexer.tokens());
    parser.parse();
    out.parse_logs = parser.logs();

    s::Encoder encoder(parser.instructions(), parser.symtab());
    const std::vector<s::sock_filter> program = encoder.encode();

    for (const auto& f : program) {
        out.program.push_back(show(f));
    }

    out.enc_logs = encoder.logs();
    out.enc_ok = encoder.ok();
    out.enc_errc = encoder.errc();
    return out;
}

// -----------------------------------------------------------------------------
// Test case shapes
// -----------------------------------------------------------------------------
struct ok_case {
    std::string              name;
    std::string              source;
    std::vector<std::string> expected;   // one "code jt jf k" per instruction
};

struct err_case {
    std::string name;
    std::string source;
    // one entry per expected error, in order: {0-based line, text the message must contain}
    std::vector<std::pair<std::size_t, std::string>> errors;
};

static std::vector<std::string> check_ok(const ok_case& tc) {
    std::vector<std::string> problems;

    const assembled out = assemble(tc.source);
    const s::source src{tc.source.data(), tc.source.size()};

    if (!out.lexed) {
        problems.push_back("the lexer failed:\n" + t::format_logs(out.lex_logs, src));
        return problems;
    }

    if (!out.parse_logs.empty()) {
        problems.push_back("the parser rejected the source:\n" + t::format_logs(out.parse_logs, src));
        return problems;
    }

    if (!out.enc_ok) {
        problems.push_back("the encoder failed:\n" + t::format_logs(out.enc_logs, src));
        return problems;
    }

    const std::size_t n = std::max(out.program.size(), tc.expected.size());

    for (std::size_t i = 0; i < n; ++i) {
        const std::string expected = i < tc.expected.size() ? tc.expected[i] : "<nothing>";
        const std::string got      = i < out.program.size() ? out.program[i] : "<nothing>";

        if (expected != got) {
            problems.push_back(fmt::format("instruction {}: expected [{}] got [{}]", i, expected, got));
        }
    }

    return problems;
}

static std::vector<std::string> check_err(const err_case& tc) {
    std::vector<std::string> problems;

    const assembled out = assemble(tc.source);
    const s::source src{tc.source.data(), tc.source.size()};

    if (!out.lexed) {
        problems.push_back("the lexer failed (this case is meant to fail in the encoder):\n" + t::format_logs(out.lex_logs, src));
        return problems;
    }

    if (!out.parse_logs.empty()) {
        problems.push_back("the parser rejected the source (this case is meant to fail in the encoder):\n" + t::format_logs(out.parse_logs, src));
        return problems;
    }

    if (out.enc_logs.size() != tc.errors.size()) {
        problems.push_back(fmt::format("expected {} error(s), got {}:\n{}", tc.errors.size(), out.enc_logs.size(), t::format_logs(out.enc_logs, src)));
        return problems;
    }

    if (out.enc_ok || out.enc_errc != tc.errors.size()) {
        problems.push_back(fmt::format("ok() is {}, errc() is {}: expected false, {}", out.enc_ok, out.enc_errc, tc.errors.size()));
    }

    if (!out.program.empty()) {
        problems.push_back(fmt::format("a program with errors must encode to nothing, got {} instruction(s)", out.program.size()));
    }

    for (std::size_t i = 0; i < tc.errors.size(); ++i) {
        const auto& [line, part] = tc.errors[i];
        const auto& got          = out.enc_logs[i];

        if (got.pos.line != line) {
            problems.push_back(fmt::format("error {}: expected on line {}, got line {}", i, line, got.pos.line));
        }

        if (!t::contains(got.msg, part)) {
            problems.push_back(fmt::format("error {}: message should contain [{}], got [{}]", i, part, got.msg));
        }
    }

    return problems;
}

// -----------------------------------------------------------------------------
// Generated cases: one table drives many lines
// -----------------------------------------------------------------------------

// every alu operation with an immediate and with x: code = 0x04 | op | (0x08 for x)
static ok_case alu_case() {
    struct alu { const char* name; unsigned op; };
    const alu all[] = {
        {"add", 0x00}, {"sub", 0x10}, {"mul", 0x20}, {"div", 0x30}, {"or", 0x40},
        {"and", 0x50}, {"lsh", 0x60}, {"rsh", 0x70}, {"mod", 0x90}, {"xor", 0xa0},
    };

    ok_case tc{"every alu operation, immediate and x forms", "", {}};

    for (const auto& a : all) {
        const std::string mn = a.name;

        tc.source += mn + " #1\n" + mn + " x\n";
        tc.expected.push_back(fmt::format("{} 0 0 1", 0x04 | a.op));
        tc.expected.push_back(fmt::format("{} 0 0 0", 0x04 | a.op | 0x08));
    }

    tc.source += "neg\nret #0\n";
    tc.expected.push_back("132 0 0 0");
    tc.expected.push_back("6 0 0 0");

    return tc;
}

// the extension numbers SKF_AD_* of <linux/filter.h>, the load reads the offset SKF_AD_OFF (-0x1000) + number
static const std::vector<std::pair<std::string, int>>& ext_numbers() {
    static const std::vector<std::pair<std::string, int>> table = {
        {"proto", 0},   {"type", 4},        {"ifidx", 8},       {"nla", 12},     {"nlan", 16},
        {"mark", 20},   {"queue", 24},      {"hatype", 28},     {"rxhash", 32},  {"cpu", 36},
        {"vlan_tci", 44}, {"vlan_avail", 48}, {"poff", 52},     {"rand", 56},    {"vlan_tpid", 60},
    };

    return table;
}

static ok_case extension_case() {
    ok_case tc{"every extension is ld [SKF_AD_OFF + n]", "", {}};

    for (const auto& [name, number] : ext_numbers()) {
        tc.source += "ld #" + name + "\n";
        tc.expected.push_back(fmt::format("32 0 0 {}", static_cast<uint32_t>(0xfffff000u + static_cast<uint32_t>(number))));
    }

    tc.source += "ret #0\n";
    tc.expected.push_back("6 0 0 0");

    return tc;
}

// every extension the data table knows (except len) must have a number here, or the encoder cannot encode it
static std::vector<std::string> extension_table_is_complete() {
    std::vector<std::string> problems;

    for (const auto& entry : s::data::EXTENSIONS) {
        if (entry.first == "len") {
            continue;
        }

        bool found = false;

        for (const auto& known : ext_numbers()) {
            if (known.first == entry.first) {
                found = true;
            }
        }

        if (!found) {
            problems.push_back("extension '" + entry.first + "' is in data::EXTENSIONS but has no number in this test, and probably none in the encoder");
        }
    }

    return problems;
}

// a conditional jump reaches 255 instructions, ja reaches much further because its distance is the whole k
static ok_case far_jump_case(const std::string& name, const std::string& jump, std::size_t fillers, const std::string& first) {
    ok_case tc{name, jump + "\n", {first}};

    for (std::size_t i = 0; i < fillers; ++i) {
        tc.source += "ld #1\n";
        tc.expected.push_back("0 0 0 1");
    }

    tc.source += "far: ret #0\n";
    tc.expected.push_back("6 0 0 0");

    return tc;
}

static err_case far_jump_error(const std::string& name, const std::string& jump, std::size_t fillers) {
    err_case tc{name, jump + "\n", {{0, "at most 255"}}};

    for (std::size_t i = 0; i < fillers; ++i) {
        tc.source += "ld #1\n";
    }

    tc.source += "far: ret #0\n";

    return tc;
}

// -----------------------------------------------------------------------------
// Cases that must encode
// -----------------------------------------------------------------------------
static std::vector<ok_case> ok_cases() {
    std::vector<ok_case> cases = {
        {
            "loads into a",
            R"(ld #7
ldi #8
ld [4]
ldh [x+2]
ldb [9]
ld [x+4]
ldb [x+1]
ld m[3]
ld #len
ld [0]
ret #0
)",
            {"0 0 0 7", "0 0 0 8", "32 0 0 4", "72 0 0 2", "48 0 0 9", "64 0 0 4", "80 0 0 1", "96 0 0 3", "128 0 0 0", "32 0 0 0", "6 0 0 0"},
        },
        {
            "loads into x",
            R"(ldx #1
ldxi #3
ldx m[2]
ldx len
ret #0
)",
            {"1 0 0 1", "1 0 0 3", "97 0 0 2", "129 0 0 0", "6 0 0 0"},
        },
        {
            // ldxb [14] is the short spelling, it is the same opcode as the long form
            "msh: both long forms and the short form are one opcode",
            R"(ldxb 4*([14]&0xf)
ldx 4*([14]&0xf)
ldxb [14]
ret #0
)",
            {"177 0 0 14", "177 0 0 14", "177 0 0 14", "6 0 0 0"},
        },
        {
            "stores",
            R"(st m[3]
stx m[15]
ret #0
)",
            {"2 0 0 3", "3 0 0 15", "6 0 0 0"},
        },
        {
            "misc and ret",
            R"(tax
txa
ret a
ret #0
ret #-1
)",
            {"7 0 0 0", "135 0 0 0", "22 0 0 0", "6 0 0 0", "6 0 0 4294967295"},
        },
        {
            // negative values are the same 32 bits as their unsigned spelling
            "numbers: hex, negative, and both ends of the 32 bit range",
            R"(ld [0x10]
ld [-4096]
ld #-2147483648
ld #4294967295
add #-5
sub -2
ret #0
)",
            {"32 0 0 16", "32 0 0 4294963200", "0 0 0 2147483648", "0 0 0 4294967295", "4 0 0 4294967291", "20 0 0 4294967294", "6 0 0 0"},
        },
        {
            "reference example: ipv4 + tcp filter, exactly what bpf_asm prints",
            R"(ldh [12]
jne #2048, drop
ldb [23]
jneq #6, drop
pass: ret #-1
drop: ret #0
)",
            {"40 0 0 12", "21 0 3 2048", "48 0 0 23", "21 0 1 6", "6 0 0 4294967295", "6 0 0 0"},
        },
        {
            // every jump of the machine, forward distance = target - (index + 1)
            "unconditional jumps put the distance in k",
            R"(jmp tcp
ja other
ld #1
tcp: ret #1
other: ret #0
)",
            {"5 0 0 2", "5 0 0 2", "0 0 0 1", "6 0 0 1", "6 0 0 0"},
        },
        {
            "a jump to the very next instruction has distance 0",
            R"(jeq #1, next
next: ret #0
)",
            {"21 0 0 1", "6 0 0 0"},
        },
        {
            "labels: several on one instruction, and a label alone on its line",
            R"(jeq #1, a1, b1
ld #1
a1:
b1: ret #0
)",
            {"21 1 1 1", "0 0 0 1", "6 0 0 0"},
        },
        {
            "case-insensitive mnemonics",
            R"(LD #1
JEQ #1, Done
Done: RET A
)",
            {"0 0 0 1", "21 0 0 1", "22 0 0 0"},
        },
    };

    cases.push_back(alu_case());
    cases.push_back(extension_case());

    // 255 is the farthest a conditional jump can go
    cases.push_back(far_jump_case("conditional jump of exactly 255", "jeq #1, far", 255, "21 255 0 1"));
    cases.push_back(far_jump_case("ja goes much further than 255", "jmp far", 300, "5 0 0 300"));

    return cases;
}

// -----------------------------------------------------------------------------
// Cases that must fail in the encoder. Each source starts at line 0.
// -----------------------------------------------------------------------------
static std::vector<err_case> err_cases() {
    std::vector<err_case> cases = {
        {"undefined label", "jmp nowhere\nret #0\n", {{0, "undefined label 'nowhere'"}}},
        {"both branches undefined are both reported", "jeq #1, n1, n2\nret #0\n", {{0, "undefined label 'n1'"}, {0, "undefined label 'n2'"}}},
        {"every bad instruction is reported, not only the first", "jmp n1\njmp n2\nret #0\n", {{0, "undefined label 'n1'"}, {1, "undefined label 'n2'"}}},
        {"backward jump", "a1: ld #1\njmp a1\nret #0\n", {{1, "backward jump to label 'a1'"}}},
        {"label at the end of the file", "jeq #1, end\nret #0\nend:\n", {{0, "not followed by an instruction"}}},
        {"immediate above 32 bits", "ld #4294967296\nret #0\n", {{0, "does not fit in 32 bits"}}},
        {"immediate below 32 bits", "ret #-2147483649\n", {{0, "does not fit in 32 bits"}}},
        {"packet offset above 32 bits", "ld [4294967296]\nret #0\n", {{0, "does not fit in 32 bits"}}},
        {"compare immediate above 32 bits", "ld #1\njeq #4294967296, end\nret #0\nend: ret #1\n", {{1, "does not fit in 32 bits"}}},
    };

    // one past the limit, on the true branch
    cases.push_back(far_jump_error("conditional jump of 256 is too far", "jeq #1, far", 256));

    // the false branch is checked too
    {
        err_case tc{"false branch of 257 is too far", "jeq #1, near, far\nnear: ret #1\n", {{0, "at most 255"}}};

        for (std::size_t i = 0; i < 256; ++i) {
            tc.source += "ld #1\n";
        }

        tc.source += "far: ret #0\n";
        cases.push_back(tc);
    }

    return cases;
}

// -----------------------------------------------------------------------------
// Forms the parser never produces but a compiler can build: the encoder must reject them, not guess
// -----------------------------------------------------------------------------
static std::vector<std::string> forms_only_a_compiler_builds() {
    std::vector<std::string> problems;

    s::instructions_t ins;
    s::token tok;

    tok.value = "st";
    ins.push_back(s::instruction{s::mnemonics::ST, s::ops::imm{5}, tok});

    tok.value = "ldh";
    ins.push_back(s::instruction{s::mnemonics::LDH, s::ops::scratch{1}, tok});

    tok.value = "ret";
    ins.push_back(s::instruction{s::mnemonics::RET, s::ops::reg_x{}, tok});

    const s::symtab_t symtab;
    s::Encoder encoder(ins, symtab);
    const std::vector<s::sock_filter> program = encoder.encode();

    if (!program.empty()) {
        problems.push_back(fmt::format("expected nothing, got {} instruction(s)", program.size()));
    }

    if (encoder.errc() != 3) {
        problems.push_back(fmt::format("expected 3 errors, got {}", encoder.errc()));
    }

    for (const auto& entry : encoder.logs()) {
        if (!t::contains(entry.msg, "cannot be encoded")) {
            problems.push_back("unexpected message [" + entry.msg + "]");
        }
    }

    return problems;
}

// -----------------------------------------------------------------------------
// The struct must be the 8 bytes of struct sock_filter, so the program can be handed to the kernel as is
// -----------------------------------------------------------------------------
static std::vector<std::string> sock_filter_layout() {
    std::vector<std::string> problems;

    if (sizeof(s::sock_filter) != 8) {
        problems.push_back(fmt::format("sizeof is {}, expected 8", sizeof(s::sock_filter)));
    }

    if (offsetof(s::sock_filter, code) != 0 || offsetof(s::sock_filter, jt) != 2 || offsetof(s::sock_filter, jf) != 3 || offsetof(s::sock_filter, k) != 4) {
        problems.push_back("the fields are not at offsets 0, 2, 3 and 4");
    }

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    // ldh [12] is 0x0028 0 0 12
    const s::sock_filter f{0x28, 0, 0, 12};
    const unsigned char expected[8] = {0x28, 0x00, 0x00, 0x00, 0x0c, 0x00, 0x00, 0x00};

    if (std::memcmp(&f, expected, 8) != 0) {
        problems.push_back("the bytes of ldh [12] are not 28 00 00 00 0c 00 00 00");
    }
#endif

    return problems;
}

int main() {
    int passed = 0;
    int failed = 0;

    const auto report = [&](const std::string& name, const std::vector<std::string>& problems) {
        t::report(name, problems.empty());

        if (problems.empty()) {
            ++passed;
            return;
        }

        ++failed;

        for (const auto& problem : problems) {
            fmt::print("      {}\n", problem);
        }
    };

    fmt::print("{}\n", fmt::styled("-- must encode --", fmt::emphasis::bold));
    for (const auto& tc : ok_cases()) {
        report(tc.name, check_ok(tc));
    }

    report("every extension of the data table has a number", extension_table_is_complete());

    fmt::print("\n{}\n", fmt::styled("-- must be rejected --", fmt::emphasis::bold));
    for (const auto& tc : err_cases()) {
        report(tc.name, check_err(tc));
    }

    report("forms only a compiler can build are rejected", forms_only_a_compiler_builds());

    fmt::print("\n{}\n", fmt::styled("-- layout --", fmt::emphasis::bold));
    report("sock_filter is the 8 bytes of struct sock_filter", sock_filter_layout());

    return t::finish(passed, failed);
}
