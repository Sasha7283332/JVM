#include "verifier.h"

#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "common.h"
#include "opcodes.h"

namespace mvm {
namespace {

std::string where(const Function& f, size_t offset) {
    return "функция " + f.name + ", смещение " + std::to_string(offset);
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
        const uint8_t* operand = &f.code[ip + 1];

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
