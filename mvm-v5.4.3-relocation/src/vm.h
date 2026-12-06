#pragma once

#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

#include "heap.h"
#include "opcodes.h"
#include "program.h"
#include "value.h"

namespace mvm {

struct VmOptions {
    bool trace = false;
    bool gcVerbose = false;
    bool stats = false;
    bool gcEnabled = true;
    bool gcMove = false;
    size_t gcThreshold = 64 * 1024;
    size_t maxFrames = 4096;
    size_t maxStack = 1 << 20;
};

// Кадр хранит границы сегментов в общих стеках.
struct Frame {
    const Function* fn = nullptr;
    size_t ip = 0;
    size_t localsBase = 0;
    size_t stackBase = 0;
};

class VM : public GcRootSource {
public:
    VM(const Program& program, const VmOptions& options);

    int run();

    void visitRoots(const std::function<void(Value&)>& visit) override;

private:
    [[noreturn]] void fail(const std::string& message) const;

    uint8_t fetchByte(Frame& f);
    uint16_t fetchU16(Frame& f);
    int32_t fetchI32(Frame& f);

    void push(const Value& v);
    Value pop();
    const Value& peek(size_t depth) const;

    void pushFrame(uint16_t functionIndex);

    int64_t expectInt(const Value& v, const char* what) const;
    ObjArray* expectArray(const Value& v, const char* what) const;

    void doAdd();
    void doArith(Op op);
    void doCompare(Op op);

    void printTraceLine(const Frame& f, size_t ip, uint8_t op) const;
    std::string stackTrace() const;
    void printStats() const;

    const Program& program_;
    VmOptions options_;
    Heap heap_;

    std::vector<Value> constants_;
    std::vector<Value> globals_;
    std::vector<Value> stack_;
    std::vector<Value> locals_;
    std::vector<Frame> frames_;

    size_t instructionsExecuted_ = 0;
};

} // namespace mvm
