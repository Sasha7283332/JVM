#include "assembler.h"

#include <cctype>
#include <map>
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

std::vector<std::string> splitWords(const std::string& s) {
    std::vector<std::string> out;
    std::istringstream in(s);
    std::string word;
    while (in >> word) out.push_back(word);
    return out;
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
    size_t offset = 0;
};

class Assembler {
public:
    Program build(const std::string& source) {
        parseLines(source);
        return emit();
    }

private:
    uint16_t internInt(long long v, int line) {
        auto it = intPool_.find(v);
        if (it != intPool_.end()) return it->second;
        if (constants_.size() >= 0xFFFF) throw SourceError(line, "пул констант переполнен");
        uint16_t idx = static_cast<uint16_t>(constants_.size());
        constants_.push_back(Constant::makeInt(static_cast<int64_t>(v)));
        intPool_[v] = idx;
        return idx;
    }

    uint16_t declareLocal(const std::string& name, int line) {
        for (size_t i = 0; i < localNames_.size(); i++) {
            if (localNames_[i] == name) {
                throw SourceError(line, "переменная " + name + " объявлена дважды");
            }
        }
        if (localNames_.size() >= 0xFFFF) throw SourceError(line, "слишком много локальных переменных");
        localNames_.push_back(name);
        return static_cast<uint16_t>(localNames_.size() - 1);
    }

    uint16_t declareGlobal(const std::string& name, int line) {
        auto it = globalIndex_.find(name);
        if (it != globalIndex_.end()) return it->second;
        if (globalNames_.size() >= 0xFFFF) throw SourceError(line, "слишком много глобальных переменных");
        uint16_t idx = static_cast<uint16_t>(globalNames_.size());
        globalNames_.push_back(name);
        globalIndex_[name] = idx;
        return idx;
    }

    void parseLines(const std::string& source) {
        std::istringstream in(source);
        std::string raw;
        int lineNo = 0;

        while (std::getline(in, raw)) {
            lineNo++;
            std::string line = trim(stripComment(raw));
            if (line.empty()) continue;

            while (true) {
                const size_t colon = line.find(':');
                if (colon == std::string::npos) break;
                const std::string label = trim(line.substr(0, colon));
                if (label.empty() || label.find(' ') != std::string::npos) break;
                if (labels_.count(label)) {
                    throw SourceError(lineNo, "метка " + label + " объявлена дважды");
                }
                labels_[label] = codeSize_;
                line = trim(line.substr(colon + 1));
                if (line.empty()) break;
            }
            if (line.empty()) continue;

            if (line[0] == '.') {
                parseDirective(line, lineNo);
                continue;
            }
            parseInstruction(line, lineNo);
        }

        if (instrs_.empty()) throw SourceError(lineNo, "в исходном тексте нет ни одной инструкции");

        const uint8_t last = instrs_.back().op;
        if (last != static_cast<uint8_t>(Op::HALT) && last != static_cast<uint8_t>(Op::JMP)) {
            throw SourceError(instrs_.back().line,
                              "программа заканчивается инструкцией " +
                                  std::string(opcodeName(last)) +
                                  ", последней должна быть halt или jmp");
        }
    }

    void parseDirective(const std::string& line, int lineNo) {
        const size_t space = line.find_first_of(" \t");
        const std::string name = line.substr(0, space);
        const std::string rest = space == std::string::npos ? "" : trim(line.substr(space));

        if (name == ".local") {
            for (const std::string& local : splitWords(rest)) declareLocal(local, lineNo);
            return;
        }
        if (name == ".global") {
            for (const std::string& g : splitWords(rest)) declareGlobal(g, lineNo);
            return;
        }
        if (name == ".globals") {
            long long n = 0;
            if (!parseInteger(trim(rest), n) || n < 0) {
                throw SourceError(lineNo, ".globals ожидает неотрицательное число");
            }
            while (globalNames_.size() < static_cast<size_t>(n)) {
                declareGlobal("g" + std::to_string(globalNames_.size()), lineNo);
            }
            return;
        }
        if (name == ".locals") {
            long long n = 0;
            if (!parseInteger(trim(rest), n) || n < 0) {
                throw SourceError(lineNo, ".locals ожидает неотрицательное число");
            }
            while (localNames_.size() < static_cast<size_t>(n)) {
                declareLocal("v" + std::to_string(localNames_.size()), lineNo);
            }
            return;
        }
        throw SourceError(lineNo, "неизвестная директива " + name);
    }

    void parseInstruction(const std::string& line, int lineNo) {
        const size_t space = line.find_first_of(" \t");
        const std::string mnemonic = line.substr(0, space);
        const std::string operand = space == std::string::npos ? "" : trim(line.substr(space));

        if (mnemonic == "push_long" || mnemonic == "PUSH_LONG") {
            long long v = 0;
            if (!parseInteger(operand, v)) throw SourceError(lineNo, "push_long ожидает целое число");
            const uint16_t idx = internInt(v, lineNo);
            addInstr(static_cast<uint8_t>(Op::CONST), std::to_string(idx), lineNo);
            return;
        }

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
        addInstr(op, operand, lineNo);
    }

    void addInstr(uint8_t op, const std::string& operand, int lineNo) {
        PendingInstr instr;
        instr.op = op;
        instr.operand = operand;
        instr.line = lineNo;
        instr.offset = codeSize_;
        codeSize_ += instructionSize(op);
        instrs_.push_back(instr);
    }

    uint16_t resolveIndexOperand(const PendingInstr& instr, OperandKind kind) {
        long long numeric = 0;
        const bool isNumber = parseInteger(instr.operand, numeric);

        switch (kind) {
            case OperandKind::LocalIdx: {
                if (!isNumber) {
                    for (size_t i = 0; i < localNames_.size(); i++) {
                        if (localNames_[i] == instr.operand) return static_cast<uint16_t>(i);
                    }
                    throw SourceError(instr.line, "неизвестная переменная " + instr.operand +
                                                      ", объявите её через .local");
                }
                if (numeric < 0 || numeric >= static_cast<long long>(localNames_.size())) {
                    throw SourceError(instr.line, "индекс локальной переменной вне диапазона");
                }
                return static_cast<uint16_t>(numeric);
            }
            case OperandKind::GlobalIdx: {
                if (!isNumber) {
                    auto it = globalIndex_.find(instr.operand);
                    if (it == globalIndex_.end()) {
                        throw SourceError(instr.line, "неизвестная глобальная переменная " +
                                                          instr.operand + ", объявите её через .global");
                    }
                    return it->second;
                }
                if (numeric < 0 || numeric >= static_cast<long long>(globalNames_.size())) {
                    throw SourceError(instr.line, "индекс глобальной переменной вне диапазона");
                }
                return static_cast<uint16_t>(numeric);
            }
            case OperandKind::ConstIdx: {
                if (!isNumber) throw SourceError(instr.line, "ожидался индекс константы");
                if (numeric < 0 || numeric >= static_cast<long long>(constants_.size())) {
                    throw SourceError(instr.line, "индекс константы вне пула");
                }
                return static_cast<uint16_t>(numeric);
            }
            default:
                throw SourceError(instr.line, "внутренняя ошибка разбора операнда");
        }
    }

    Program emit() {
        Program p;
        p.constants = constants_;
        p.localNames = localNames_;
        p.globalNames = globalNames_;
        p.numLocals = static_cast<uint16_t>(localNames_.size());
        p.numGlobals = static_cast<uint16_t>(globalNames_.size());
        p.code.reserve(codeSize_);

        for (const PendingInstr& instr : instrs_) {
            writeU8(p.code, instr.op);
            const OperandKind kind = opcodeOperand(instr.op);
            switch (kind) {
                case OperandKind::None:
                    break;
                case OperandKind::Imm32: {
                    long long v = 0;
                    if (!parseInteger(instr.operand, v)) {
                        throw SourceError(instr.line, "ожидалось целое число, получено " + instr.operand);
                    }
                    if (v < INT32_MIN || v > INT32_MAX) {
                        throw SourceError(instr.line,
                                          "число не помещается в 32 бита, используйте push_long");
                    }
                    writeI32(p.code, static_cast<int32_t>(v));
                    break;
                }
                case OperandKind::Jump: {
                    long long rel = 0;
                    if (parseInteger(instr.operand, rel)) {
                        writeI32(p.code, static_cast<int32_t>(rel));
                        break;
                    }
                    auto it = labels_.find(instr.operand);
                    if (it == labels_.end()) {
                        throw SourceError(instr.line, "неизвестная метка " + instr.operand);
                    }
                    const long long target = static_cast<long long>(it->second);
                    const long long next =
                        static_cast<long long>(instr.offset + instructionSize(instr.op));
                    writeI32(p.code, static_cast<int32_t>(target - next));
                    break;
                }
                default:
                    writeU16(p.code, resolveIndexOperand(instr, kind));
                    break;
            }
        }
        return p;
    }

    std::vector<Constant> constants_;
    std::map<long long, uint16_t> intPool_;
    std::vector<std::string> localNames_;
    std::vector<std::string> globalNames_;
    std::map<std::string, uint16_t> globalIndex_;
    std::map<std::string, size_t> labels_;
    std::vector<PendingInstr> instrs_;
    size_t codeSize_ = 0;
};

} // namespace

Program assemble(const std::string& source) {
    Assembler a;
    return a.build(source);
}

} // namespace mvm
