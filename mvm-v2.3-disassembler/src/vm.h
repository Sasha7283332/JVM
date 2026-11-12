#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "opcodes.h"
#include "program.h"
#include "value.h"

namespace mvm {

struct VmOptions {
    size_t maxStack = 1 << 20;
};

class VM {
public:
    VM(const Program& program, const VmOptions& options);

    int run();

private:
    [[noreturn]] void fail(const std::string& message) const;

    uint8_t fetchByte();
    uint16_t fetchU16();
    int32_t fetchI32();

    void push(const Value& v);
    Value pop();
    const Value& peek(size_t depth) const;

    int64_t expectInt(const Value& v, const char* what) const;

    void doArith(Op op);
    void doCompare(Op op);
    void jump(int32_t rel);

    const Program& program_;
    VmOptions options_;

    std::vector<Value> constants_;
    std::vector<Value> globals_;
    std::vector<Value> locals_;
    std::vector<Value> stack_;

    size_t ip_ = 0;
};

} // namespace mvm
