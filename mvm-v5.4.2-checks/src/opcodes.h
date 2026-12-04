#pragma once

#include <cstdint>
#include <string>

namespace mvm {

enum class OperandKind : uint8_t {
    None,
    Imm32,
    ConstIdx,
    LocalIdx,
    GlobalIdx,
    FuncIdx,
    Jump        // смещение перехода от конца инструкции, i32
};

#define MVM_OPCODE_LIST(X)                       \
    X(NOP,        0x00, OperandKind::None)       \
    X(POP,        0x01, OperandKind::None)       \
    X(DUP,        0x02, OperandKind::None)       \
    X(SWAP,       0x03, OperandKind::None)       \
    X(PUSH_INT,   0x04, OperandKind::Imm32)      \
    X(PUSH_NIL,   0x05, OperandKind::None)       \
    X(PUSH_TRUE,  0x06, OperandKind::None)       \
    X(PUSH_FALSE, 0x07, OperandKind::None)       \
    X(CONST,      0x08, OperandKind::ConstIdx)   \
    X(LOAD,       0x10, OperandKind::LocalIdx)   \
    X(STORE,      0x11, OperandKind::LocalIdx)   \
    X(GLOAD,      0x12, OperandKind::GlobalIdx)  \
    X(GSTORE,     0x13, OperandKind::GlobalIdx)  \
    X(ADD,        0x20, OperandKind::None)       \
    X(SUB,        0x21, OperandKind::None)       \
    X(MUL,        0x22, OperandKind::None)       \
    X(DIV,        0x23, OperandKind::None)       \
    X(MOD,        0x24, OperandKind::None)       \
    X(NEG,        0x25, OperandKind::None)       \
    X(EQ,         0x30, OperandKind::None)       \
    X(NE,         0x31, OperandKind::None)       \
    X(LT,         0x32, OperandKind::None)       \
    X(LE,         0x33, OperandKind::None)       \
    X(GT,         0x34, OperandKind::None)       \
    X(GE,         0x35, OperandKind::None)       \
    X(NOT,        0x36, OperandKind::None)       \
    X(JMP,        0x40, OperandKind::Jump)       \
    X(JZ,         0x41, OperandKind::Jump)       \
    X(JNZ,        0x42, OperandKind::Jump)       \
    X(CALL,       0x50, OperandKind::FuncIdx)    \
    X(RET,        0x51, OperandKind::None)       \
    X(NEWARR,     0x60, OperandKind::None)       \
    X(ALOAD,      0x61, OperandKind::None)       \
    X(ASTORE,     0x62, OperandKind::None)       \
    X(ALEN,       0x63, OperandKind::None)       \
    X(TO_STR,     0x64, OperandKind::None)       \
    X(WEAKREF,    0x65, OperandKind::None)       \
    X(WEAKGET,    0x66, OperandKind::None)       \
    X(PRINT,      0x70, OperandKind::None)       \
    X(PRINTLN,    0x71, OperandKind::None)       \
    X(READ_INT,   0x72, OperandKind::None)       \
    X(READ_STR,   0x73, OperandKind::None)       \
    X(GC,         0x7E, OperandKind::None)       \
    X(HALT,       0x7F, OperandKind::None)

enum class Op : uint8_t {
#define X(name, code, kind) name = code,
    MVM_OPCODE_LIST(X)
#undef X
};

inline size_t operandSize(OperandKind k) {
    switch (k) {
        case OperandKind::None:      return 0;
        case OperandKind::Imm32:     return 4;
        case OperandKind::Jump:      return 4;
        default:                     return 2;
    }
}

bool isKnownOpcode(uint8_t code);
const char* opcodeName(uint8_t code);
OperandKind opcodeOperand(uint8_t code);
size_t instructionSize(uint8_t code);

bool lookupOpcode(const std::string& name, uint8_t& out);

} // namespace mvm
