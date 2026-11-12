#include "disassembler.h"

#include <cstdio>
#include <ostream>
#include <sstream>

#include "common.h"
#include "opcodes.h"

namespace mvm {
namespace {

std::string pad(const std::string& s, size_t width) {
    std::string r = s;
    while (r.size() < width) r += ' ';
    return r;
}

std::string hex4(size_t v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04zu", v);
    return buf;
}

std::string localName(const Program& p, uint16_t idx) {
    if (idx < p.localNames.size()) return p.localNames[idx];
    return "";
}

std::string globalName(const Program& p, uint16_t idx) {
    if (idx < p.globalNames.size()) return p.globalNames[idx];
    return "";
}

std::string constantText(const Program& p, uint16_t idx) {
    if (idx >= p.constants.size()) return "<вне пула>";
    return std::to_string(p.constants[idx].intValue);
}

} // namespace

std::string formatInstruction(const Program& program, size_t offset) {
    if (offset >= program.code.size()) return "<вне кода>";

    const uint8_t op = program.code[offset];
    if (!isKnownOpcode(op)) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "<опкод 0x%02X>", op);
        return buf;
    }

    const OperandKind kind = opcodeOperand(op);
    const std::string mnemonic = pad(opcodeName(op), 10);
    if (kind == OperandKind::None) {
        std::string r = mnemonic;
        while (!r.empty() && r.back() == ' ') r.pop_back();
        return r;
    }

    if (offset + instructionSize(op) > program.code.size()) return mnemonic + "<обрыв операнда>";
    const uint8_t* operand = &program.code[offset + 1];
    std::ostringstream out;

    switch (kind) {
        case OperandKind::Imm32:
            out << mnemonic << readI32(operand);
            break;
        case OperandKind::ConstIdx: {
            uint16_t idx = readU16(operand);
            out << mnemonic << idx << "  ; " << constantText(program, idx);
            break;
        }
        case OperandKind::LocalIdx: {
            uint16_t idx = readU16(operand);
            out << mnemonic << idx;
            const std::string name = localName(program, idx);
            if (!name.empty()) out << "  ; " << name;
            break;
        }
        case OperandKind::GlobalIdx: {
            uint16_t idx = readU16(operand);
            out << mnemonic << idx;
            const std::string name = globalName(program, idx);
            if (!name.empty()) out << "  ; " << name;
            break;
        }
        case OperandKind::Jump: {
            int32_t rel = readI32(operand);
            const size_t target = offset + instructionSize(op) + static_cast<size_t>(rel);
            out << mnemonic << (rel >= 0 ? "+" : "") << rel << "  ; -> " << hex4(target);
            break;
        }
        default:
            out << mnemonic;
            break;
    }
    return out.str();
}

void disassembleProgram(const Program& program, std::ostream& out) {
    out << "; глобальных переменных: " << program.numGlobals;
    if (!program.globalNames.empty()) {
        out << " (";
        for (size_t i = 0; i < program.globalNames.size(); i++) {
            if (i > 0) out << ", ";
            out << i << "=" << program.globalNames[i];
        }
        out << ")";
    }
    out << "\n; локальных переменных: " << program.numLocals;
    if (!program.localNames.empty()) {
        out << " (";
        for (size_t i = 0; i < program.localNames.size(); i++) {
            if (i > 0) out << ", ";
            out << i << "=" << program.localNames[i];
        }
        out << ")";
    }
    out << "\n; пул констант: " << program.constants.size() << "\n";
    for (size_t i = 0; i < program.constants.size(); i++) {
        out << ";   " << i << ": " << constantText(program, static_cast<uint16_t>(i)) << "\n";
    }
    out << "\n; код, " << program.code.size() << " байт\n";

    size_t ip = 0;
    while (ip < program.code.size()) {
        const uint8_t op = program.code[ip];
        out << "  " << hex4(ip) << "  " << formatInstruction(program, ip) << "\n";
        if (!isKnownOpcode(op)) break;
        ip += instructionSize(op);
    }
}

} // namespace mvm
