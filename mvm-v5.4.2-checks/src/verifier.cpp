#include "verifier.h"

#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "common.h"
#include "opcodes.h"

namespace mvm {
namespace {

std::string where(const Function& f, size_t offset) {
    return "функция " + f.name + ", смещение " + std::to_string(offset);
}

// Для каждой команды заданы минимальная глубина стека и её изменение.
// Число аргументов CALL задаёт таблица функций.
void stackEffect(const Program& p, uint8_t opByte, const uint8_t* operand, int& needs,
                 int& delta) {
    const Op op = static_cast<Op>(opByte);
    switch (op) {
        case Op::NOP:
        case Op::JMP:
        case Op::GC:
        case Op::HALT:
            needs = 0; delta = 0; break;

        case Op::PUSH_INT:
        case Op::PUSH_NIL:
        case Op::PUSH_TRUE:
        case Op::PUSH_FALSE:
        case Op::CONST:
        case Op::LOAD:
        case Op::GLOAD:
        case Op::READ_INT:
        case Op::READ_STR:
            needs = 0; delta = 1; break;

        case Op::POP:
        case Op::STORE:
        case Op::GSTORE:
        case Op::PRINT:
        case Op::PRINTLN:
        case Op::JZ:
        case Op::JNZ:
            needs = 1; delta = -1; break;

        case Op::DUP:
            needs = 1; delta = 1; break;

        case Op::NEG:
        case Op::NOT:
        case Op::NEWARR:
        case Op::ALEN:
        case Op::TO_STR:
        case Op::WEAKREF:
        case Op::WEAKGET:
            needs = 1; delta = 0; break;

        case Op::SWAP:
            needs = 2; delta = 0; break;

        case Op::ADD:
        case Op::SUB:
        case Op::MUL:
        case Op::DIV:
        case Op::MOD:
        case Op::EQ:
        case Op::NE:
        case Op::LT:
        case Op::LE:
        case Op::GT:
        case Op::GE:
        case Op::ALOAD:
            needs = 2; delta = -1; break;

        case Op::ASTORE:
            needs = 3; delta = -3; break;

        case Op::RET:
            needs = 1; delta = -1; break;

        case Op::CALL: {
            const uint16_t idx = readU16(operand);
            const int arity = static_cast<int>(p.functions[idx].arity);
            needs = arity;
            delta = 1 - arity;
            break;
        }
    }
}

// В точке слияния ветвей глубина стека должна совпадать.
void verifyStackDepth(const Program& p, const Function& f) {
    std::map<size_t, int> depthAt;
    std::vector<std::pair<size_t, int>> work;
    work.emplace_back(static_cast<size_t>(0), 0);

    while (!work.empty()) {
        size_t ip = work.back().first;
        int depth = work.back().second;
        work.pop_back();

        while (true) {
            auto seen = depthAt.find(ip);
            if (seen != depthAt.end()) {
                if (seen->second != depth) {
                    throw LoadError(where(f, ip) + ": в эту точку можно прийти с глубиной стека " +
                                    std::to_string(seen->second) + " и " + std::to_string(depth) +
                                    ", код неверен");
                }
                break;  // путь уже пройден с той же глубиной
            }
            depthAt[ip] = depth;

            const uint8_t op = f.code[ip];
            const size_t size = instructionSize(op);
            const uint8_t* operand = f.code.data() + ip + 1;

            int needs = 0;
            int delta = 0;
            stackEffect(p, op, operand, needs, delta);

            if (depth < needs) {
                throw LoadError(where(f, ip) + ": инструкции " + opcodeName(op) +
                                " не хватает значений на стеке: нужно " + std::to_string(needs) +
                                ", есть " + std::to_string(depth));
            }
            depth += delta;

            const Op kind = static_cast<Op>(op);
            if (kind == Op::RET || kind == Op::HALT) break;

            if (opcodeOperand(op) == OperandKind::Jump) {
                const int32_t rel = readI32(operand);
                const size_t target = static_cast<size_t>(static_cast<long long>(ip + size) + rel);
                if (kind == Op::JMP) {
                    ip = target;
                    continue;
                }
                work.emplace_back(target, depth);
            }

            ip += size;
        }
    }
}

void verifyFunction(const Program& p, const Function& f) {
    if (f.arity > f.numLocals) {
        throw LoadError("функция " + f.name + ": параметров " + std::to_string(f.arity) +
                        ", а слотов локальных переменных только " + std::to_string(f.numLocals));
    }
    if (f.code.empty()) {
        throw LoadError("функция " + f.name + ": пустой код");
    }

    // Границы инструкций и диапазоны операндов.
    std::set<size_t> starts;
    std::vector<std::pair<size_t, size_t>> jumps;  // смещение инструкции, цель
    size_t ip = 0;
    uint8_t lastOp = 0;

    while (ip < f.code.size()) {
        starts.insert(ip);
        uint8_t op = f.code[ip];
        lastOp = op;

        if (!isKnownOpcode(op)) {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "0x%02X", op);
            throw LoadError(where(f, ip) + ": неизвестный опкод " + buf);
        }

        const size_t size = instructionSize(op);
        if (ip + size > f.code.size()) {
            throw LoadError(where(f, ip) + ": инструкция " + opcodeName(op) +
                            " обрывается на конце кода функции");
        }

        const OperandKind kind = opcodeOperand(op);
        const uint8_t* operand = f.code.data() + ip + 1;

        switch (kind) {
            case OperandKind::ConstIdx: {
                uint16_t idx = readU16(operand);
                if (idx >= p.constants.size()) {
                    throw LoadError(where(f, ip) + ": индекс константы " + std::to_string(idx) +
                                    " выходит за пул из " + std::to_string(p.constants.size()));
                }
                break;
            }
            case OperandKind::LocalIdx: {
                uint16_t idx = readU16(operand);
                if (idx >= f.numLocals) {
                    throw LoadError(where(f, ip) + ": локальная переменная " + std::to_string(idx) +
                                    " выходит за " + std::to_string(f.numLocals) + " слотов");
                }
                break;
            }
            case OperandKind::GlobalIdx: {
                uint16_t idx = readU16(operand);
                if (idx >= p.numGlobals) {
                    throw LoadError(where(f, ip) + ": глобальная переменная " + std::to_string(idx) +
                                    " выходит за " + std::to_string(p.numGlobals) + " слотов");
                }
                break;
            }
            case OperandKind::FuncIdx: {
                uint16_t idx = readU16(operand);
                if (idx >= p.functions.size()) {
                    throw LoadError(where(f, ip) + ": вызов функции с индексом " +
                                    std::to_string(idx) + ", а функций всего " +
                                    std::to_string(p.functions.size()));
                }
                break;
            }
            case OperandKind::Jump: {
                int32_t rel = readI32(operand);
                long long target = static_cast<long long>(ip + size) + rel;
                if (target < 0 || static_cast<size_t>(target) >= f.code.size()) {
                    throw LoadError(where(f, ip) + ": переход за пределы кода функции (цель " +
                                    std::to_string(target) + ", размер кода " +
                                    std::to_string(f.code.size()) + ")");
                }
                jumps.emplace_back(ip, static_cast<size_t>(target));
                break;
            }
            default:
                break;
        }

        ip += size;
    }

    if (ip != f.code.size()) {
        throw LoadError("функция " + f.name + ": код обрывается посередине инструкции");
    }

    // Переходы допустимы только на начало инструкции.
    for (const auto& jump : jumps) {
        if (starts.find(jump.second) == starts.end()) {
            throw LoadError(where(f, jump.first) + ": переход в середину инструкции (цель " +
                            std::to_string(jump.second) + ")");
        }
    }

    if (lastOp != static_cast<uint8_t>(Op::RET) && lastOp != static_cast<uint8_t>(Op::HALT) &&
        lastOp != static_cast<uint8_t>(Op::JMP)) {
        throw LoadError("функция " + f.name + ": код заканчивается инструкцией " +
                        opcodeName(lastOp) + ", исполнение уйдёт за конец функции. "
                        "Последней должна быть RET, HALT или JMP");
    }

    verifyStackDepth(p, f);
}

} // namespace

void verifyProgram(const Program& p) {
    if (p.functions.empty()) throw LoadError("в программе нет функций");

    if (p.entry >= p.functions.size()) {
        throw LoadError("точка входа " + std::to_string(p.entry) + " выходит за список из " +
                        std::to_string(p.functions.size()) + " функций");
    }
    if (p.functions[p.entry].arity != 0) {
        throw LoadError("функция точки входа " + p.functions[p.entry].name +
                        " не должна иметь параметров");
    }

    for (const Function& f : p.functions) verifyFunction(p, f);
}

} // namespace mvm
