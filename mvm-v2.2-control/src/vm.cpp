#include "vm.h"

#include <cstdio>
#include <iostream>
#include <sstream>

#include "common.h"
#include "opcodes.h"

namespace mvm {

VM::VM(const Program& program, const VmOptions& options)
    : program_(program), options_(options) {
    constants_.reserve(program_.constants.size());
    for (const Constant& c : program_.constants) {
        constants_.push_back(Value::integer(c.intValue));
    }

    globals_.assign(program_.numGlobals, Value::nil());
    locals_.assign(program_.numLocals, Value::nil());
    stack_.reserve(1024);
}

void VM::fail(const std::string& message) const {
    std::ostringstream out;
    out << message << " (смещение " << ip_ << ")";
    throw VmError(out.str());
}

uint8_t VM::fetchByte() {
    if (ip_ >= program_.code.size()) fail("исполнение ушло за конец кода");
    return program_.code[ip_++];
}

uint16_t VM::fetchU16() {
    if (ip_ + 2 > program_.code.size()) fail("операнд инструкции обрывается на конце кода");
    uint16_t v = readU16(&program_.code[ip_]);
    ip_ += 2;
    return v;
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
        case Op::MOD:
            if (b == 0) fail("остаток от деления на ноль");
            push(Value::integer(a % b));
            break;
        default: fail("внутренняя ошибка: doArith вызван не для арифметики");
    }
}

void VM::doCompare(Op op) {
    const Value b = pop();
    const Value a = pop();

    if (op == Op::EQ) { push(Value::boolean(valuesEqual(a, b))); return; }
    if (op == Op::NE) { push(Value::boolean(!valuesEqual(a, b))); return; }

    const char* name = opcodeName(static_cast<uint8_t>(op));
    const int64_t x = expectInt(a, name);
    const int64_t y = expectInt(b, name);
    switch (op) {
        case Op::LT: push(Value::boolean(x < y)); break;
        case Op::LE: push(Value::boolean(x <= y)); break;
        case Op::GT: push(Value::boolean(x > y)); break;
        case Op::GE: push(Value::boolean(x >= y)); break;
        default: fail("внутренняя ошибка: doCompare вызван не для сравнения");
    }
}

void VM::jump(int32_t rel) {
    const long long target = static_cast<long long>(ip_) + rel;
    if (target < 0 || static_cast<size_t>(target) >= program_.code.size()) {
        fail("переход за пределы кода, цель " + std::to_string(target));
    }
    ip_ = static_cast<size_t>(target);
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

            case Op::PUSH_NIL:
                push(Value::nil());
                break;

            case Op::PUSH_TRUE:
                push(Value::boolean(true));
                break;

            case Op::PUSH_FALSE:
                push(Value::boolean(false));
                break;

            case Op::CONST: {
                uint16_t idx = fetchU16();
                if (idx >= constants_.size()) fail("индекс константы вне пула");
                push(constants_[idx]);
                break;
            }

            case Op::LOAD: {
                uint16_t idx = fetchU16();
                if (idx >= locals_.size()) fail("чтение несуществующей локальной переменной");
                push(locals_[idx]);
                break;
            }

            case Op::STORE: {
                uint16_t idx = fetchU16();
                if (idx >= locals_.size()) fail("запись в несуществующую локальную переменную");
                locals_[idx] = pop();
                break;
            }

            case Op::GLOAD: {
                uint16_t idx = fetchU16();
                if (idx >= globals_.size()) fail("чтение несуществующей глобальной переменной");
                push(globals_[idx]);
                break;
            }

            case Op::GSTORE: {
                uint16_t idx = fetchU16();
                if (idx >= globals_.size()) fail("запись в несуществующую глобальную переменную");
                globals_[idx] = pop();
                break;
            }

            case Op::ADD:
            case Op::SUB:
            case Op::MUL:
            case Op::DIV:
            case Op::MOD:
                doArith(static_cast<Op>(opByte));
                break;

            case Op::NEG: {
                Value v = pop();
                push(Value::integer(-expectInt(v, "NEG")));
                break;
            }

            case Op::EQ:
            case Op::NE:
            case Op::LT:
            case Op::LE:
            case Op::GT:
            case Op::GE:
                doCompare(static_cast<Op>(opByte));
                break;

            case Op::NOT:
                push(Value::boolean(!isTruthy(pop())));
                break;

            case Op::JMP:
                jump(fetchI32());
                break;

            case Op::JZ:
            case Op::JNZ: {
                int32_t rel = fetchI32();
                const bool truthy = isTruthy(pop());
                const bool take = (static_cast<Op>(opByte) == Op::JZ) ? !truthy : truthy;
                if (take) jump(rel);
                break;
            }

            case Op::PRINT:
                std::cout << toDisplayString(pop());
                break;

            case Op::PRINTLN:
                std::cout << toDisplayString(pop()) << "\n";
                break;

            case Op::READ_INT: {
                long long v = 0;
                if (!(std::cin >> v)) fail("не удалось прочитать целое число со стандартного ввода");
                push(Value::integer(static_cast<int64_t>(v)));
                break;
            }

            case Op::HALT:
                std::cout.flush();
                return 0;
        }
    }
}

} // namespace mvm
