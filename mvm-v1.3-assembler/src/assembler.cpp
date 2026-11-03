#include "assembler.h"

#include <cctype>
#include <sstream>
#include <vector>

#include "common.h"
#include "opcodes.h"

namespace mvm {
namespace {

std::string trim(const std::string& s) {
    size_t b = 0;
    size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) b++;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) e--;
    return s.substr(b, e - b);
}

std::string stripComment(const std::string& line) {
    const size_t pos = line.find_first_of(";#");
    if (pos == std::string::npos) return line;
    return line.substr(0, pos);
}

bool parseInteger(const std::string& text, long long& out) {
    if (text.empty()) return false;
    try {
        size_t used = 0;
        out = std::stoll(text, &used, 0);
        return used == text.size();
    } catch (...) {
        return false;
    }
}

struct PendingInstr {
    uint8_t op = 0;
    std::string operand;
    int line = 0;
};

class Assembler {
public:
    Program build(const std::string& source) {
        parseLines(source);
        return emit();
    }

private:
    void parseLines(const std::string& source) {
        std::istringstream in(source);
        std::string raw;
        int lineNo = 0;

        while (std::getline(in, raw)) {
            lineNo++;
            const std::string line = trim(stripComment(raw));
            if (line.empty()) continue;
            parseInstruction(line, lineNo);
        }

        if (instrs_.empty()) throw SourceError(lineNo, "в исходном тексте нет ни одной инструкции");

        if (instrs_.back().op != static_cast<uint8_t>(Op::HALT)) {
            throw SourceError(instrs_.back().line,
                              "программа заканчивается инструкцией " +
                                  std::string(opcodeName(instrs_.back().op)) +
                                  ", последней должна быть halt");
        }
    }

    void parseInstruction(const std::string& line, int lineNo) {
        const size_t space = line.find_first_of(" \t");
        const std::string mnemonic = line.substr(0, space);
        const std::string operand = space == std::string::npos ? "" : trim(line.substr(space));

        uint8_t op = 0;
        if (!lookupOpcode(mnemonic, op)) {
            throw SourceError(lineNo, "неизвестная инструкция " + mnemonic);
        }
        if (opcodeOperand(op) == OperandKind::None && !operand.empty()) {
            throw SourceError(lineNo, std::string(opcodeName(op)) + " не принимает операнд");
        }
        if (opcodeOperand(op) != OperandKind::None && operand.empty()) {
            throw SourceError(lineNo, std::string(opcodeName(op)) + " требует операнд");
        }

        PendingInstr instr;
        instr.op = op;
        instr.operand = operand;
        instr.line = lineNo;
        instrs_.push_back(instr);
    }

    Program emit() {
        Program p;
        for (const PendingInstr& instr : instrs_) {
            writeU8(p.code, instr.op);
            if (opcodeOperand(instr.op) == OperandKind::None) continue;

            long long v = 0;
            if (!parseInteger(instr.operand, v)) {
                throw SourceError(instr.line, "ожидалось целое число, получено " + instr.operand);
            }
            if (v < INT32_MIN || v > INT32_MAX) {
                throw SourceError(instr.line, "число не помещается в 32 бита");
            }
            writeI32(p.code, static_cast<int32_t>(v));
        }
        return p;
    }

    std::vector<PendingInstr> instrs_;
};

} // namespace

Program assemble(const std::string& source) {
    Assembler a;
    return a.build(source);
}

} // namespace mvm
