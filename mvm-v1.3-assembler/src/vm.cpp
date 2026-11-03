#include "vm.h"

#include <cstdio>
#include <iostream>
#include <sstream>

#include "common.h"
#include "opcodes.h"

namespace mvm {

VM::VM(const Program& program, const VmOptions& options)
    : program_(program), options_(options) {
    stack_.reserve(1024);
}

void VM::fail(const std::string& message) const {
    std::ostringstream out;
    out << message << " (смещение " << ip_ << ")";
    throw VmError(out.str());
}

int32_t VM::fetchI32() {
    if (ip_ + 4 > program_.code.size()) fail("операнд инструкции обрывается на конце кода");
    int32_t v = readI32(&program_.code[ip_]);
    ip_ += 4;
    return v;
}

void VM::push(const Value& v) {
    if (stack_.size() >= options_.maxStack) fail("переполнение стека операндов");
    stack_.push_back(v);
}

Value VM::pop() {
    if (stack_.empty()) fail("стек операндов пуст, инструкции не хватает аргумента");
    Value v = stack_.back();
    stack_.pop_back();
    return v;
}

const Value& VM::peek(size_t depth) const {
    if (stack_.size() < depth + 1) {
        fail("на стеке операндов меньше значений, чем нужно инструкции");
    }
    return stack_[stack_.size() - depth - 1];
}

int64_t VM::expectInt(const Value& v, const char* what) const {
    if (!v.isInt()) {
        fail(std::string(what) + ": ожидалось целое число, получено " + typeNameOf(v) +
             " (" + toDisplayString(v) + ")");
    }
    return v.num;
}

void VM::doArith(Op op) {
    const Value bv = pop();
    const Value av = pop();
    const int64_t b = expectInt(bv, opcodeName(static_cast<uint8_t>(op)));
    const int64_t a = expectInt(av, opcodeName(static_cast<uint8_t>(op)));

    switch (op) {
        case Op::ADD: push(Value::integer(a + b)); break;
        case Op::SUB: push(Value::integer(a - b)); break;
        case Op::MUL: push(Value::integer(a * b)); break;
        case Op::DIV:
            if (b == 0) fail("деление на ноль");
            push(Value::integer(a / b));
            break;
        default: fail("внутренняя ошибка: doArith вызван не для арифметики");
    }
}

int VM::run() {
    for (;;) {
        if (ip_ >= program_.code.size()) fail("исполнение ушло за конец кода");

        const uint8_t opByte = program_.code[ip_];
        if (!isKnownOpcode(opByte)) {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "0x%02X", opByte);
            fail(std::string("неизвестный опкод ") + buf);
        }

        ip_++;

        switch (static_cast<Op>(opByte)) {
            case Op::NOP:
                break;

            case Op::POP:
                pop();
                break;

            case Op::DUP:
                push(peek(0));
                break;

            case Op::SWAP: {
                Value b = pop();
                Value a = pop();
                push(b);
                push(a);
                break;
            }

            case Op::PUSH_INT:
                push(Value::integer(fetchI32()));
                break;

            case Op::ADD:
            case Op::SUB:
            case Op::MUL:
            case Op::DIV:
                doArith(static_cast<Op>(opByte));
                break;

            case Op::PRINT:
                std::cout << toDisplayString(pop());
                break;

            case Op::PRINTLN:
                std::cout << toDisplayString(pop()) << "\n";
                break;

            case Op::HALT:
                std::cout.flush();
                return 0;
        }
    }
}

} // namespace mvm
