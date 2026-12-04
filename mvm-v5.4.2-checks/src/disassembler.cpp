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

std::string localName(const Function& fn, uint16_t idx) {
    if (idx < fn.localNames.size()) return fn.localNames[idx];
    return "";
}

std::string globalName(const Program& p, uint16_t idx) {
    if (idx < p.globalNames.size()) return p.globalNames[idx];
    return "";
}

std::string constantText(const Program& p, uint16_t idx) {
    if (idx >= p.constants.size()) return "<вне пула>";
    const Constant& c = p.constants[idx];
    if (c.tag == ConstTag::Int) return std::to_string(c.intValue);
    return quoteString(c.strValue);
}

} // namespace

std::string quoteString(const std::string& s) {
    std::string out = "\"";
    for (char ch : s) {
        switch (ch) {
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            default:   out += ch; break;
        }
    }
    out += "\"";
    return out;
}

std::string formatInstruction(const Program& program, const Function& fn, size_t offset) {
    if (offset >= fn.code.size()) return "<вне кода>";

    const uint8_t op = fn.code[offset];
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

    if (offset + instructionSize(op) > fn.code.size()) return mnemonic + "<обрыв операнда>";
    const uint8_t* operand = &fn.code[offset + 1];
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
            const std::string name = localName(fn, idx);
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
        case OperandKind::FuncIdx: {
            uint16_t idx = readU16(operand);
            out << mnemonic << idx;
            if (idx < program.functions.size()) out << "  ; " << program.functions[idx].name;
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

void disassembleFunction(const Program& program, const Function& fn, std::ostream& out) {
    out << "функция " << fn.name << " (параметров " << fn.arity << ", слотов локальных "
        << fn.numLocals << ", байт кода " << fn.code.size() << ")\n";

    if (!fn.localNames.empty()) {
        out << "  переменные:";
        for (size_t i = 0; i < fn.localNames.size(); i++) {
            out << " " << i << "=" << fn.localNames[i];
        }
        out << "\n";
    }

    size_t ip = 0;
    while (ip < fn.code.size()) {
        const uint8_t op = fn.code[ip];
        out << "  " << hex4(ip) << "  " << formatInstruction(program, fn, ip) << "\n";
        if (!isKnownOpcode(op)) break;
        ip += instructionSize(op);
    }
    out << "\n";
}

void disassembleProgram(const Program& program, std::ostream& out) {
    out << "; точка входа: ";
    if (program.entry < program.functions.size()) {
        out << program.functions[program.entry].name;
    } else {
        out << "<неверный индекс " << program.entry << ">";
    }
    out << "\n; глобальных переменных: " << program.numGlobals;
    if (!program.globalNames.empty()) {
        out << " (";
        for (size_t i = 0; i < program.globalNames.size(); i++) {
            if (i > 0) out << ", ";
            out << i << "=" << program.globalNames[i];
        }
        out << ")";
    }
    out << "\n";

    out << "; пул констант: " << program.constants.size() << "\n";
    for (size_t i = 0; i < program.constants.size(); i++) {
        out << ";   " << i << ": " << constantText(program, static_cast<uint16_t>(i)) << "\n";
    }
    out << "\n";

    for (const Function& fn : program.functions) disassembleFunction(program, fn, out);
}

} // namespace mvm
