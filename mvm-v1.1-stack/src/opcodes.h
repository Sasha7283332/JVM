#pragma once

#include <cstdint>
#include <string>

namespace mvm {

enum class OperandKind : uint8_t {
    None,
    Imm32
};

#define MVM_OPCODE_LIST(X)                       \
    X(NOP,        0x00, OperandKind::None)       \
    X(POP,        0x01, OperandKind::None)       \
    X(DUP,        0x02, OperandKind::None)       \
    X(SWAP,       0x03, OperandKind::None)       \
    X(PUSH_INT,   0x04, OperandKind::Imm32)      \
    X(ADD,        0x20, OperandKind::None)       \
    X(SUB,        0x21, OperandKind::None)       \
    X(MUL,        0x22, OperandKind::None)       \
    X(DIV,        0x23, OperandKind::None)       \
    X(PRINT,      0x70, OperandKind::None)       \
    X(PRINTLN,    0x71, OperandKind::None)       \
    X(HALT,       0x7F, OperandKind::None)

enum class Op : uint8_t {
#define X(name, code, kind) name = code,
    MVM_OPCODE_LIST(X)
#undef X
};

inline size_t operandSize(OperandKind k) {
    return k == OperandKind::None ? 0 : 4;
}

bool isKnownOpcode(uint8_t code);
const char* opcodeName(uint8_t code);
OperandKind opcodeOperand(uint8_t code);
size_t instructionSize(uint8_t code);

bool lookupOpcode(const std::string& name, uint8_t& out);

} // namespace mvm
