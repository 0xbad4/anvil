#pragma once

#include <vector>
#include "parser.h"

namespace anvil::s
{

    #define vholds(X, Y) std::holds_alternative<X>(Y)
    #define vget(X, Y) std::get<X>(Y)

    // one classic BPF instruction, 8 bytes, the layout of 'struct sock_filter' in <linux/filter.h>
    struct sock_filter {
        uint16_t code;
        uint8_t  jt;
        uint8_t  jf;
        uint32_t k;
    };

    static_assert(sizeof(sock_filter) == 8, "a classic BPF instruction is 8 bytes");

    class Encoder : public BaseObj {

        public:
            Encoder(const instructions_t& ins, const symtab_t& st) noexcept : instructions(ins), symtab(st) {}

            // encodes a validated program, returns an empty vector if an error was reported
            std::vector<sock_filter> encode() noexcept {
                std::vector<sock_filter> program;
                program.reserve(instructions.size());

                for (size_t i = 0; i < instructions.size(); ++i) {
                    sock_filter filter{0, 0, 0, 0};

                    // keep going after an error, to report as many as possible
                    if (encode_instruction(i, filter)) {
                        program.push_back(filter);
                    }
                }

                if (!ok()) {
                    return {};
                }

                return program;
            }

        protected:
            // instruction class, bits 0-2 of code
            static constexpr uint16_t C_LD   = 0x00;
            static constexpr uint16_t C_LDX  = 0x01;
            static constexpr uint16_t C_ST   = 0x02;
            static constexpr uint16_t C_STX  = 0x03;
            static constexpr uint16_t C_ALU  = 0x04;
            static constexpr uint16_t C_JMP  = 0x05;
            static constexpr uint16_t C_RET  = 0x06;
            static constexpr uint16_t C_MISC = 0x07;

            // load size, bits 3-4
            static constexpr uint16_t SZ_W = 0x00;
            static constexpr uint16_t SZ_H = 0x08;
            static constexpr uint16_t SZ_B = 0x10;

            // load mode, bits 5-7
            static constexpr uint16_t MD_IMM = 0x00;
            static constexpr uint16_t MD_ABS = 0x20;
            static constexpr uint16_t MD_IND = 0x40;
            static constexpr uint16_t MD_MEM = 0x60;
            static constexpr uint16_t MD_LEN = 0x80;
            static constexpr uint16_t MD_MSH = 0xa0;

            // operand source of alu and jumps, bit 3
            static constexpr uint16_t SRC_K = 0x00;
            static constexpr uint16_t SRC_X = 0x08;

            // alu operation, bits 4-7
            static constexpr uint16_t AL_ADD = 0x00;
            static constexpr uint16_t AL_SUB = 0x10;
            static constexpr uint16_t AL_MUL = 0x20;
            static constexpr uint16_t AL_DIV = 0x30;
            static constexpr uint16_t AL_OR  = 0x40;
            static constexpr uint16_t AL_AND = 0x50;
            static constexpr uint16_t AL_LSH = 0x60;
            static constexpr uint16_t AL_RSH = 0x70;
            static constexpr uint16_t AL_NEG = 0x80;
            static constexpr uint16_t AL_MOD = 0x90;
            static constexpr uint16_t AL_XOR = 0xa0;

            // jump operation, bits 4-7
            static constexpr uint16_t JP_JA   = 0x00;
            static constexpr uint16_t JP_JEQ  = 0x10;
            static constexpr uint16_t JP_JGT  = 0x20;
            static constexpr uint16_t JP_JGE  = 0x30;
            static constexpr uint16_t JP_JSET = 0x40;

            // what ret returns, bits 3-4
            static constexpr uint16_t RV_K = 0x00;
            static constexpr uint16_t RV_A = 0x10;

            // misc operation, bits 3-7
            static constexpr uint16_t MS_TAX = 0x00;
            static constexpr uint16_t MS_TXA = 0x80;

            // jt and jf are 8 bits
            static constexpr uint32_t MAX_COND_DISTANCE = 255;

            const instructions_t& instructions;
            const symtab_t&       symtab;

            bool encode_instruction(size_t i, sock_filter& out) noexcept {
                const instruction& ins = instructions[i];
                const mnemonics mn = ins.mnemonic;

                if (is_ld(mn)) {
                    return encode_ld(ins, out);
                }

                if (is_ldx(mn)) {
                    return encode_ldx(ins, out);
                }

                if (mn == mnemonics::ST || mn == mnemonics::STX) {
                    return encode_store(ins, out);
                }

                if (is_alu(mn)) {
                    return encode_alu(ins, out);
                }

                if (vholds(ops::jmp_label, ins.ops) || vholds(ops::jmp_cond, ins.ops)) {
                    return encode_jump(i, ins, out);
                }

                switch (mn) {
                    case mnemonics::RET:
                        return encode_ret(ins, out);

                    case mnemonics::TAX:
                        out.code = code_of(C_MISC, MS_TAX);
                        return true;

                    case mnemonics::TXA:
                        out.code = code_of(C_MISC, MS_TXA);
                        return true;

                    default:
                        return cannot_encode(ins);
                }
            }

            // ld, ldi, ldh, ldb: load into a
            bool encode_ld(const instruction& ins, sock_filter& out) noexcept {
                // the size only matters for packet loads, every other load is a word
                uint16_t size = SZ_W;

                if (ins.mnemonic == mnemonics::LDH) {
                    size = SZ_H;
                }
                else if (ins.mnemonic == mnemonics::LDB) {
                    size = SZ_B;
                }

                // ld #k
                if (vholds(ops::imm, ins.ops) && size == SZ_W) {
                    out.code = code_of(C_LD, SZ_W, MD_IMM);
                    return to_u32(ins, vget(ops::imm, ins.ops).k, "immediate", out.k);
                }

                // ld [k], ldh [k], ldb [k]
                if (vholds(ops::pkt_abs, ins.ops)) {
                    out.code = code_of(C_LD, size, MD_ABS);
                    return to_u32(ins, vget(ops::pkt_abs, ins.ops).k, "packet offset", out.k);
                }

                // ld [x+k], ldh [x+k], ldb [x+k]
                if (vholds(ops::pkt_ind, ins.ops)) {
                    out.code = code_of(C_LD, size, MD_IND);
                    return to_u32(ins, vget(ops::pkt_ind, ins.ops).k, "packet offset", out.k);
                }

                // ld M[k]
                if (vholds(ops::scratch, ins.ops) && size == SZ_W) {
                    out.code = code_of(C_LD, SZ_W, MD_MEM);
                    return to_u32(ins, vget(ops::scratch, ins.ops).k, "scratch memory index", out.k);
                }

                // ld #len has its own mode, every other extension is a load from an offset just below the packet
                if (vholds(ops::ext, ins.ops) && size == SZ_W) {
                    const extension kind = vget(ops::ext, ins.ops).kind;

                    if (kind == extension::Len) {
                        out.code = code_of(C_LD, SZ_W, MD_LEN);
                        out.k = 0;
                        return true;
                    }

                    int number = 0;

                    if (!ext_number(kind, number)) {
                        return cannot_encode(ins);
                    }

                    out.code = code_of(C_LD, SZ_W, MD_ABS);
                    out.k = static_cast<uint32_t>(data::PKT_DATA_OFF + number);
                    return true;
                }

                return cannot_encode(ins);
            }

            // ldx, ldxi, ldxb: load into x
            bool encode_ldx(const instruction& ins, sock_filter& out) noexcept {
                // ldx #k
                if (vholds(ops::imm, ins.ops) && ins.mnemonic != mnemonics::LDXB) {
                    out.code = code_of(C_LDX, SZ_W, MD_IMM);
                    return to_u32(ins, vget(ops::imm, ins.ops).k, "immediate", out.k);
                }

                // ldx M[k]
                if (vholds(ops::scratch, ins.ops) && ins.mnemonic != mnemonics::LDXB) {
                    out.code = code_of(C_LDX, SZ_W, MD_MEM);
                    return to_u32(ins, vget(ops::scratch, ins.ops).k, "scratch memory index", out.k);
                }

                // ldx #len
                if (vholds(ops::ext, ins.ops) && ins.mnemonic != mnemonics::LDXB) {
                    if (vget(ops::ext, ins.ops).kind != extension::Len) {
                        return cannot_encode(ins);
                    }

                    out.code = code_of(C_LDX, SZ_W, MD_LEN);
                    out.k = 0;
                    return true;
                }

                // ldx 4*([k]&0xf) and ldxb 4*([k]&0xf)
                if (vholds(ops::msh, ins.ops)) {
                    out.code = code_of(C_LDX, SZ_B, MD_MSH);
                    return to_u32(ins, vget(ops::msh, ins.ops).k, "packet offset", out.k);
                }

                // ldxb [k] is the short spelling of ldxb 4*([k]&0xf)
                if (ins.mnemonic == mnemonics::LDXB && vholds(ops::pkt_abs, ins.ops)) {
                    out.code = code_of(C_LDX, SZ_B, MD_MSH);
                    return to_u32(ins, vget(ops::pkt_abs, ins.ops).k, "packet offset", out.k);
                }

                return cannot_encode(ins);
            }

            // st M[k], stx M[k]
            bool encode_store(const instruction& ins, sock_filter& out) noexcept {
                if (!vholds(ops::scratch, ins.ops)) {
                    return cannot_encode(ins);
                }

                if (ins.mnemonic == mnemonics::ST) {
                    out.code = code_of(C_ST);
                }
                else {
                    out.code = code_of(C_STX);
                }

                return to_u32(ins, vget(ops::scratch, ins.ops).k, "scratch memory index", out.k);
            }

            // add, sub, mul, div, mod, and, or, xor, lsh, rsh, neg
            bool encode_alu(const instruction& ins, sock_filter& out) noexcept {
                uint16_t op = 0;

                switch (ins.mnemonic) {
                    case mnemonics::ADD:
                        op = AL_ADD;
                        break;

                    case mnemonics::SUB:
                        op = AL_SUB;
                        break;

                    case mnemonics::MUL:
                        op = AL_MUL;
                        break;

                    case mnemonics::DIV:
                        op = AL_DIV;
                        break;

                    case mnemonics::MOD:
                        op = AL_MOD;
                        break;

                    case mnemonics::AND:
                        op = AL_AND;
                        break;

                    case mnemonics::OR:
                        op = AL_OR;
                        break;

                    case mnemonics::XOR:
                        op = AL_XOR;
                        break;

                    case mnemonics::LSH:
                        op = AL_LSH;
                        break;

                    case mnemonics::RSH:
                        op = AL_RSH;
                        break;

                    case mnemonics::NEG:
                        // neg has no operand
                        out.code = code_of(C_ALU, AL_NEG);
                        out.k = 0;
                        return true;

                    default:
                        return cannot_encode(ins);
                }

                // add #k
                if (vholds(ops::imm, ins.ops)) {
                    out.code = code_of(C_ALU, op, SRC_K);
                    return to_u32(ins, vget(ops::imm, ins.ops).k, "immediate", out.k);
                }

                // add x
                if (vholds(ops::reg_x, ins.ops)) {
                    out.code = code_of(C_ALU, op, SRC_X);
                    out.k = 0;
                    return true;
                }

                return cannot_encode(ins);
            }

            // ja, jmp and every conditional jump
            bool encode_jump(size_t i, const instruction& ins, sock_filter& out) noexcept {
                // ja L: the distance is the whole 32 bit k, jt and jf are not used
                if (vholds(ops::jmp_label, ins.ops)) {
                    uint32_t distance = 0;

                    if (!distance_to(i, vget(ops::jmp_label, ins.ops).label, distance)) {
                        return false;
                    }

                    out.code = code_of(C_JMP, JP_JA, SRC_K);
                    out.k = distance;
                    return true;
                }

                const auto& op = vget(ops::jmp_cond, ins.ops);
                uint16_t jump_op = 0;
                bool negated = false;

                // there is no jne, jlt or jle in the machine: they are jeq, jge and jgt with the two targets swapped
                switch (ins.mnemonic) {
                    case mnemonics::JEQ:
                        jump_op = JP_JEQ;
                        break;

                    case mnemonics::JGT:
                        jump_op = JP_JGT;
                        break;

                    case mnemonics::JGE:
                        jump_op = JP_JGE;
                        break;

                    case mnemonics::JSET:
                        jump_op = JP_JSET;
                        break;

                    case mnemonics::JNE:
                        jump_op = JP_JEQ;
                        negated = true;
                        break;

                    case mnemonics::JLT:
                        jump_op = JP_JGE;
                        negated = true;
                        break;

                    case mnemonics::JLE:
                        jump_op = JP_JGT;
                        negated = true;
                        break;

                    default:
                        return cannot_encode(ins);
                }

                // what the jump compares a with
                uint16_t src = SRC_K;
                uint32_t k = 0;

                if (vholds(ops::imm, op.rhs)) {
                    if (!to_u32(ins, vget(ops::imm, op.rhs).k, "immediate", k)) {
                        return false;
                    }
                }
                else {
                    src = SRC_X;
                }

                // distance to the true label, and to the false label (no false label falls through, distance 0)
                uint32_t true_distance = 0;
                uint32_t false_distance = 0;
                bool valid = true;

                if (!distance_to(i, op.lt, true_distance)) {
                    valid = false;
                }

                if (op.lf.has_value() && !distance_to(i, *op.lf, false_distance)) {
                    valid = false;
                }

                if (!valid) {
                    return false;
                }

                // jt and jf are 8 bits
                if (true_distance > MAX_COND_DISTANCE) {
                    report_far(op.lt, true_distance);
                    valid = false;
                }

                if (op.lf.has_value() && false_distance > MAX_COND_DISTANCE) {
                    report_far(*op.lf, false_distance);
                    valid = false;
                }

                if (!valid) {
                    return false;
                }

                uint32_t jt = true_distance;
                uint32_t jf = false_distance;

                if (negated) {
                    jt = false_distance;
                    jf = true_distance;
                }

                out.code = code_of(C_JMP, jump_op, src);
                out.jt = static_cast<uint8_t>(jt);
                out.jf = static_cast<uint8_t>(jf);
                out.k = k;
                return true;
            }

            // ret #k, ret a
            bool encode_ret(const instruction& ins, sock_filter& out) noexcept {
                if (vholds(ops::imm, ins.ops)) {
                    out.code = code_of(C_RET, RV_K);
                    return to_u32(ins, vget(ops::imm, ins.ops).k, "immediate", out.k);
                }

                if (vholds(ops::reg_a, ins.ops)) {
                    out.code = code_of(C_RET, RV_A);
                    out.k = 0;
                    return true;
                }

                return cannot_encode(ins);
            }

            // how many instructions to skip after instruction 'i' to land on the label
            bool distance_to(size_t i, const token& label, uint32_t& distance) noexcept {
                const auto it = symtab.find(label.value);

                if (it == symtab.end()) {
                    report("undefined label '" + label.value + "'", label.pos, log_type::ERROR);
                    return false;
                }

                const size_t target = static_cast<size_t>(it->second.address);

                if (target <= i) {
                    report("backward jump to label '" + label.value + "', classic BPF only jumps forward", label.pos, log_type::ERROR);
                    return false;
                }

                if (target >= instructions.size()) {
                    report("label '" + label.value + "' is not followed by an instruction", label.pos, log_type::ERROR);
                    return false;
                }

                distance = static_cast<uint32_t>(target - (i + 1));
                return true;
            }

            void report_far(const token& label, uint32_t distance) noexcept {
                report("label '" + label.value + "' is " + std::to_string(distance) + " instructions away, a conditional jump reaches at most " + std::to_string(MAX_COND_DISTANCE), label.pos, log_type::ERROR);
            }

            // Utils

            // the 32 bit k of an instruction: the AST stores int64, so a value that does not fit is an error, never truncated
            bool to_u32(const instruction& ins, int64_t value, const char* what, uint32_t& out) noexcept {
                if (value < INT32_MIN || value > UINT32_MAX) {
                    report(std::string(what) + " " + std::to_string(value) + " does not fit in 32 bits", ins.tok.pos, log_type::ERROR);
                    return false;
                }

                out = static_cast<uint32_t>(value);
                return true;
            }

            bool cannot_encode(const instruction& ins) noexcept {
                report("'" + ins.tok.value + "' cannot be encoded with this operand", ins.tok.pos, log_type::ERROR);
                return false;
            }

            static uint16_t code_of(uint16_t a, uint16_t b = 0, uint16_t c = 0) noexcept {
                return static_cast<uint16_t>(a | b | c);
            }

            // SKF_AD_* number of an extension, the load reads the offset SKF_AD_OFF + number
            static bool ext_number(extension kind, int& number) noexcept {
                switch (kind) {
                    case extension::Proto:
                        number = 0;
                        return true;

                    case extension::Type:
                        number = 4;
                        return true;

                    case extension::Ifidx:
                        number = 8;
                        return true;

                    case extension::Nla:
                        number = 12;
                        return true;

                    case extension::Nlan:
                        number = 16;
                        return true;

                    case extension::Mark:
                        number = 20;
                        return true;

                    case extension::Queue:
                        number = 24;
                        return true;

                    case extension::Hatype:
                        number = 28;
                        return true;

                    case extension::Rxhash:
                        number = 32;
                        return true;

                    case extension::Cpu:
                        number = 36;
                        return true;

                    case extension::VlanTci:
                        number = 44;
                        return true;

                    case extension::VlanAvail:
                        number = 48;
                        return true;

                    case extension::Poff:
                        number = 52;
                        return true;

                    case extension::Rand:
                        number = 56;
                        return true;

                    case extension::VlanTpid:
                        number = 60;
                        return true;

                    default:
                        return false;
                }
            }

            static bool is_ld(mnemonics mn) noexcept {
                return mn == mnemonics::LD || mn == mnemonics::LDI || mn == mnemonics::LDH || mn == mnemonics::LDB;
            }

            static bool is_ldx(mnemonics mn) noexcept {
                return mn == mnemonics::LDX || mn == mnemonics::LDXI || mn == mnemonics::LDXB;
            }

            static bool is_alu(mnemonics mn) noexcept {
                switch (mn) {
                    case mnemonics::ADD:
                    case mnemonics::SUB:
                    case mnemonics::MUL:
                    case mnemonics::DIV:
                    case mnemonics::MOD:
                    case mnemonics::NEG:
                    case mnemonics::AND:
                    case mnemonics::OR:
                    case mnemonics::XOR:
                    case mnemonics::LSH:
                    case mnemonics::RSH:
                        return true;

                    default:
                        return false;
                }
            }
    };
    

    #undef vholds
    #undef vget
} // namespace anvil::s