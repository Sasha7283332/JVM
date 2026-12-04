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
    bool inString = false;
    for (size_t i = 0; i < line.size(); i++) {
        const char c = line[i];
        if (inString) {
            if (c == '\\') { i++; continue; }
            if (c == '"') inString = false;
            continue;
        }
        if (c == '"') { inString = true; continue; }
        if (c == ';' || c == '#') return line.substr(0, i);
    }
    return line;
}

std::vector<std::string> splitWords(const std::string& s) {
    std::vector<std::string> out;
    std::istringstream in(s);
    std::string word;
    while (in >> word) out.push_back(word);
    return out;
}

std::string parseStringLiteral(const std::string& text, int line) {
    const std::string s = trim(text);
    if (s.size() < 2 || s.front() != '"' || s.back() != '"') {
        throw SourceError(line, "ожидался строковый литерал в кавычках");
    }
    std::string out;
    for (size_t i = 1; i + 1 < s.size(); i++) {
        char c = s[i];
        if (c != '\\') { out += c; continue; }
        if (i + 2 >= s.size()) throw SourceError(line, "незавершённая escape-последовательность");
        i++;
        switch (s[i]) {
            case 'n':  out += '\n'; break;
            case 't':  out += '\t'; break;
            case 'r':  out += '\r'; break;
            case '0':  out += '\0'; break;
            case '\\': out += '\\'; break;
            case '"':  out += '"';  break;
            default:
                throw SourceError(line, std::string("неизвестная escape-последовательность \\") + s[i]);
        }
    }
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

struct PendingFunc {
    std::string name;
    uint16_t arity = 0;
    std::vector<std::string> localNames;
    std::vector<PendingInstr> instrs;
    std::map<std::string, size_t> labels;
    size_t codeSize = 0;
    int line = 0;
};

class Assembler {
public:
    Program build(const std::string& source) {
        parseLines(source);
        return emit();
    }

private:
    uint16_t internString(const std::string& s, int line) {
        auto it = stringPool_.find(s);
        if (it != stringPool_.end()) return it->second;
        if (constants_.size() >= 0xFFFF) throw SourceError(line, "пул констант переполнен");
        uint16_t idx = static_cast<uint16_t>(constants_.size());
        constants_.push_back(Constant::makeStr(s));
        stringPool_[s] = idx;
        return idx;
    }

    uint16_t internInt(long long v, int line) {
        auto it = intPool_.find(v);
        if (it != intPool_.end()) return it->second;
        if (constants_.size() >= 0xFFFF) throw SourceError(line, "пул констант переполнен");
        uint16_t idx = static_cast<uint16_t>(constants_.size());
        constants_.push_back(Constant::makeInt(static_cast<int64_t>(v)));
        intPool_[v] = idx;
        return idx;
    }

    uint16_t declareGlobal(const std::string& name, int line) {
        auto it = globalIndex_.find(name);
        if (it != globalIndex_.end()) throw SourceError(line, "переменная " + name + " объявлена дважды");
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
                if (label.empty() || label.find(' ') != std::string::npos ||
                    label.find('"') != std::string::npos) {
                    break;
                }
                if (currentIdx_ < 0) throw SourceError(lineNo, "метка вне функции");
                PendingFunc& fn = funcs_[static_cast<size_t>(currentIdx_)];
                if (fn.labels.count(label)) {
                    throw SourceError(lineNo, "метка " + label + " объявлена дважды");
                }
                fn.labels[label] = fn.codeSize;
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

        if (currentIdx_ >= 0) {
            const PendingFunc& fn = funcs_[static_cast<size_t>(currentIdx_)];
            throw SourceError(fn.line, "функция " + fn.name + " не закрыта директивой .end");
        }
        if (funcs_.empty()) throw SourceError(lineNo, "в исходном тексте нет ни одной функции");
    }

    void parseDirective(const std::string& line, int lineNo) {
        const size_t space = line.find_first_of(" \t");
        const std::string name = line.substr(0, space);
        const std::string rest = space == std::string::npos ? "" : trim(line.substr(space));

        if (name == ".func") {
            if (currentIdx_ >= 0) throw SourceError(lineNo, "вложенные функции не поддерживаются");
            parseFuncHeader(rest, lineNo);
            return;
        }
        if (name == ".end") {
            if (currentIdx_ < 0) throw SourceError(lineNo, ".end без .func");
            currentIdx_ = -1;
            return;
        }
        if (name == ".local") {
            if (currentIdx_ < 0) throw SourceError(lineNo, ".local вне функции");
            for (const std::string& local : splitWords(rest)) {
                addLocal(funcs_[static_cast<size_t>(currentIdx_)], local, lineNo);
            }
            return;
        }
        if (name == ".global") {
            if (currentIdx_ >= 0) throw SourceError(lineNo, ".global должна быть вне функции");
            for (const std::string& g : splitWords(rest)) declareGlobal(g, lineNo);
            return;
        }
        if (name == ".globals") {
            long long n = 0;
            if (!parseInteger(trim(rest), n) || n < 0) {
                throw SourceError(lineNo, ".globals ожидает неотрицательное число");
            }
            if (n > 65535) throw SourceError(lineNo, "слишком много глобальных переменных");
            size_t id = globalNames_.size();
            while (globalNames_.size() < static_cast<size_t>(n)) {
                const auto candidate = "g" + std::to_string(id++);
                if (!globalIndex_.count(candidate)) declareGlobal(candidate, lineNo);
            }
            return;
        }
        if (name == ".entry") {
            if (rest.empty()) throw SourceError(lineNo, ".entry ожидает имя функции");
            entryName_ = trim(rest);
            return;
        }
        throw SourceError(lineNo, "неизвестная директива " + name);
    }

    void addLocal(PendingFunc& fn, const std::string& name, int lineNo) {
        for (const std::string& existing : fn.localNames) {
            if (existing == name) {
                throw SourceError(lineNo, "переменная " + name + " объявлена дважды");
            }
        }
        if (fn.localNames.size() >= 0xFFFF) throw SourceError(lineNo, "слишком много локальных переменных");
        fn.localNames.push_back(name);
    }

    void parseFuncHeader(const std::string& rest, int lineNo) {
        if (rest.empty()) throw SourceError(lineNo, ".func ожидает имя функции");

        std::string name = rest;
        std::vector<std::string> params;

        const size_t open = rest.find('(');
        if (open != std::string::npos) {
            if (rest.back() != ')') throw SourceError(lineNo, "в заголовке функции не закрыта скобка");
            name = trim(rest.substr(0, open));
            const std::string inner = trim(rest.substr(open + 1, rest.size() - open - 2));
            std::string param;
            std::istringstream ps(inner);
            while (std::getline(ps, param, ',')) {
                const std::string p = trim(param);
                if (!p.empty()) params.push_back(p);
            }
        }
        name = trim(name);
        if (name.empty()) throw SourceError(lineNo, ".func ожидает имя функции");
        for (const PendingFunc& f : funcs_) {
            if (f.name == name) throw SourceError(lineNo, "функция " + name + " объявлена дважды");
        }

        funcs_.push_back(PendingFunc());
        PendingFunc& fn = funcs_.back();
        fn.name = name;
        fn.line = lineNo;
        fn.arity = static_cast<uint16_t>(params.size());
        for (const std::string& p : params) addLocal(fn, p, lineNo);
        currentIdx_ = static_cast<int>(funcs_.size()) - 1;
    }

    void parseInstruction(const std::string& line, int lineNo) {
        if (currentIdx_ < 0) throw SourceError(lineNo, "инструкция вне функции");

        const size_t space = line.find_first_of(" \t");
        const std::string mnemonic = line.substr(0, space);
        const std::string operand = space == std::string::npos ? "" : trim(line.substr(space));

        if (mnemonic == "push_str" || mnemonic == "PUSH_STR") {
            const uint16_t idx = internString(parseStringLiteral(operand, lineNo), lineNo);
            addInstr(static_cast<uint8_t>(Op::CONST), std::to_string(idx), lineNo);
            return;
        }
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
        PendingFunc& fn = funcs_[static_cast<size_t>(currentIdx_)];
        instr.offset = fn.codeSize;
        fn.codeSize += instructionSize(op);
        fn.instrs.push_back(instr);
    }

    int findFuncIndex(const std::string& name) const {
        for (size_t i = 0; i < funcs_.size(); i++) {
            if (funcs_[i].name == name) return static_cast<int>(i);
        }
        return -1;
    }

    uint16_t resolveIndexOperand(const PendingFunc& fn, const PendingInstr& instr, OperandKind kind) {
        long long numeric = 0;
        const bool isNumber = parseInteger(instr.operand, numeric);

        switch (kind) {
            case OperandKind::LocalIdx: {
                if (!isNumber) {
                    for (size_t i = 0; i < fn.localNames.size(); i++) {
                        if (fn.localNames[i] == instr.operand) return static_cast<uint16_t>(i);
                    }
                    throw SourceError(instr.line, "неизвестная переменная " + instr.operand +
                                                      ", объявите её через .local");
                }
                if (numeric < 0 || numeric >= static_cast<long long>(fn.localNames.size())) {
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
            case OperandKind::FuncIdx: {
                if (!isNumber) {
                    const int idx = findFuncIndex(instr.operand);
                    if (idx < 0) throw SourceError(instr.line, "неизвестная функция " + instr.operand);
                    return static_cast<uint16_t>(idx);
                }
                if (numeric < 0 || numeric >= static_cast<long long>(funcs_.size())) {
                    throw SourceError(instr.line, "индекс функции вне диапазона");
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
        p.globalNames = globalNames_;
        p.numGlobals = static_cast<uint16_t>(globalNames_.size());

        for (const PendingFunc& fn : funcs_) {
            Function out;
            out.name = fn.name;
            out.arity = fn.arity;
            out.numLocals = static_cast<uint16_t>(fn.localNames.size());
            out.localNames = fn.localNames;
            out.code.reserve(fn.codeSize);

            for (const PendingInstr& instr : fn.instrs) {
                writeU8(out.code, instr.op);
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
                        writeI32(out.code, static_cast<int32_t>(v));
                        break;
                    }
                    case OperandKind::Jump: {
                        long long rel = 0;
                        if (parseInteger(instr.operand, rel)) {
                            if (rel < INT32_MIN || rel > INT32_MAX)
                                throw SourceError(instr.line, "смещение перехода не помещается в 32 бита");
                            writeI32(out.code, static_cast<int32_t>(rel));
                            break;
                        }
                        auto it = fn.labels.find(instr.operand);
                        if (it == fn.labels.end()) {
                            throw SourceError(instr.line, "неизвестная метка " + instr.operand);
                        }
                        const long long target = static_cast<long long>(it->second);
                        const long long next =
                            static_cast<long long>(instr.offset + instructionSize(instr.op));
                        if (target - next < INT32_MIN || target - next > INT32_MAX)
                            throw SourceError(instr.line, "слишком далёкий переход");
                        writeI32(out.code, static_cast<int32_t>(target - next));
                        break;
                    }
                    default:
                        writeU16(out.code, resolveIndexOperand(fn, instr, kind));
                        break;
                }
            }
            p.functions.push_back(std::move(out));
        }

        const int entry = findFuncIndex(entryName_);
        if (entry < 0) {
            throw SourceError(funcs_.front().line,
                              "точка входа " + entryName_ + " не найдена, укажите её через .entry");
        }
        p.entry = static_cast<uint16_t>(entry);
        return p;
    }

    std::vector<Constant> constants_;
    std::map<std::string, uint16_t> stringPool_;
    std::map<long long, uint16_t> intPool_;
    std::vector<std::string> globalNames_;
    std::map<std::string, uint16_t> globalIndex_;
    std::vector<PendingFunc> funcs_;
    int currentIdx_ = -1;
    std::string entryName_ = "main";
};

} // namespace

Program assemble(const std::string& source) {
    Assembler a;
    return a.build(source);
}

} // namespace mvm
