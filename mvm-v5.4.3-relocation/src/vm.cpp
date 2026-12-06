#include "vm.h"

#include <cstdio>
#include <iostream>
#include <sstream>

#include "common.h"
#include "disassembler.h"
#include "object.h"
#include "opcodes.h"

namespace mvm {

VM::VM(const Program& program, const VmOptions& options)
    : program_(program), options_(options) {
    heap_.setRootSource(this);
    heap_.setMoving(options_.gcMove);
    heap_.setVerbose(options_.gcVerbose);
    heap_.setThreshold(options_.gcThreshold);
    heap_.setEnabled(options_.gcEnabled);

    // Строки из пула остаются корнями на всё время исполнения.
    constants_.reserve(program_.constants.size());
    for (const Constant& c : program_.constants) {
        if (c.tag == ConstTag::Int) {
            constants_.push_back(Value::integer(c.intValue));
        } else {
            constants_.push_back(Value::object(heap_.allocString(c.strValue)));
        }
    }

    globals_.assign(program_.numGlobals, Value::nil());
    frames_.reserve(options_.maxFrames);
    stack_.reserve(1024);
}

void VM::visitRoots(const std::function<void(Value&)>& visit) {
    for (Value& v : constants_) visit(v);
    for (Value& v : globals_) visit(v);
    for (Value& v : stack_) visit(v);
    for (Value& v : locals_) visit(v);
}

std::string VM::stackTrace() const {
    const size_t top = 8;
    const size_t bottom = 2;
    std::ostringstream out;

    for (size_t i = frames_.size(); i-- > 0;) {
        const size_t fromTop = frames_.size() - 1 - i;
        if (frames_.size() > top + bottom + 1 && fromTop == top) {
            out << "\n  ... ещё " << (frames_.size() - top - bottom) << " кадров";
            i = bottom;  // следующая итерация даст i == bottom - 1
            continue;
        }
        const Frame& f = frames_[i];
        out << "\n  в " << f.fn->name << " (смещение " << f.ip << ")";
    }
    return out.str();
}

void VM::fail(const std::string& message) const {
    std::ostringstream out;
    out << message;
    if (!frames_.empty()) out << stackTrace();
    throw VmError(out.str());
}

uint8_t VM::fetchByte(Frame& f) {
    if (f.ip >= f.fn->code.size()) fail("исполнение ушло за конец кода функции");
    return f.fn->code[f.ip++];
}

uint16_t VM::fetchU16(Frame& f) {
    if (f.ip + 2 > f.fn->code.size()) fail("операнд инструкции обрывается на конце кода");
    uint16_t v = readU16(&f.fn->code[f.ip]);
    f.ip += 2;
    return v;
}

int32_t VM::fetchI32(Frame& f) {
    if (f.ip + 4 > f.fn->code.size()) fail("операнд инструкции обрывается на конце кода");
    int32_t v = readI32(&f.fn->code[f.ip]);
    f.ip += 4;
    return v;
}

void VM::push(const Value& v) {
    if (stack_.size() >= options_.maxStack) fail("переполнение стека операндов");
    stack_.push_back(v);
}

Value VM::pop() {
    if (stack_.empty() || stack_.size() <= frames_.back().stackBase) {
        fail("стек операндов пуст, инструкции не хватает аргумента");
    }
    Value v = stack_.back();
    stack_.pop_back();
    return v;
}

const Value& VM::peek(size_t depth) const {
    if (stack_.size() < depth + 1 || stack_.size() - depth - 1 < frames_.back().stackBase) {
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

ObjArray* VM::expectArray(const Value& v, const char* what) const {
    if (!v.isRef() || v.ref == nullptr || v.ref->type != ObjType::Array) {
        fail(std::string(what) + ": ожидался массив, получено " + typeNameOf(v));
    }
    return static_cast<ObjArray*>(v.ref);
}

void VM::pushFrame(uint16_t functionIndex) {
    const Function& fn = program_.functions[functionIndex];
    if (frames_.size() >= options_.maxFrames) {
        fail("переполнение стека вызовов, глубина " + std::to_string(frames_.size()) +
             " (возможно, бесконечная рекурсия)");
    }
    const size_t base = frames_.empty() ? 0 : frames_.back().stackBase;
    if (stack_.size() < base || stack_.size() - base < fn.arity) {
        fail("вызов " + fn.name + ": на стеке меньше аргументов, чем параметров (" +
             std::to_string(fn.arity) + ")");
    }

    const size_t argStart = stack_.size() - fn.arity;
    const size_t localsBase = locals_.size();
    locals_.resize(localsBase + fn.numLocals, Value::nil());
    for (uint16_t i = 0; i < fn.arity; i++) {
        locals_[localsBase + i] = stack_[argStart + i];
    }
    stack_.resize(argStart);

    Frame f;
    f.fn = &fn;
    f.ip = 0;
    f.localsBase = localsBase;
    f.stackBase = stack_.size();
    frames_.push_back(f);
}

void VM::doAdd() {
    const Value& b = peek(0);
    const Value& a = peek(1);

    if (a.isInt() && b.isInt()) {
        if ((b.num > 0 && a.num > INT64_MAX - b.num) ||
            (b.num < 0 && a.num < INT64_MIN - b.num)) fail("ADD: переполнение int64");
        int64_t result = a.num + b.num;
        stack_.pop_back();
        stack_.pop_back();
        push(Value::integer(result));
        return;
    }

    const bool aStr = a.isRef() && a.ref != nullptr && a.ref->type == ObjType::String;
    const bool bStr = b.isRef() && b.ref != nullptr && b.ref->type == ObjType::String;
    if (aStr || bStr) {
        // Оба операнда должны оставаться корнями до конца выделения памяти.
        const std::string text = toDisplayString(a) + toDisplayString(b);
        ObjString* s = heap_.allocString(text);
        stack_.pop_back();
        stack_.pop_back();
        push(Value::object(s));
        return;
    }

    fail("ADD: нельзя сложить " + typeNameOf(a) + " и " + typeNameOf(b));
}

void VM::doArith(Op op) {
    const Value bv = pop();
    const Value av = pop();
    const int64_t b = expectInt(bv, opcodeName(static_cast<uint8_t>(op)));
    const int64_t a = expectInt(av, opcodeName(static_cast<uint8_t>(op)));

    switch (op) {
        case Op::SUB:
            if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b))
                fail("SUB: переполнение int64");
            push(Value::integer(a - b));
            break;
        case Op::MUL:
            if ((a > 0 && (b > INT64_MAX / a || b < INT64_MIN / a)) ||
                (a < 0 && b > 0 && a < INT64_MIN / b) ||
                (a < 0 && b < 0 && a < INT64_MAX / b))
                fail("MUL: переполнение int64");
            push(Value::integer(a * b));
            break;
        case Op::DIV:
            if (b == 0) fail("деление на ноль");
            if (a == INT64_MIN && b == -1) fail("DIV: переполнение int64");
            push(Value::integer(a / b));
            break;
        case Op::MOD:
            if (b == 0) fail("остаток от деления на ноль");
            push(Value::integer(b == -1 ? 0 : a % b));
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

void VM::printTraceLine(const Frame& f, size_t ip, uint8_t op) const {
    (void)op;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04zu", ip);

    std::string head = "[" + f.fn->name + " @" + buf + "] " + formatInstruction(program_, *f.fn, ip);
    while (head.size() < 52) head += ' ';

    std::ostringstream line;
    line << head << "| стек:";
    const size_t shown = 4;
    const size_t base = f.stackBase;
    size_t start = stack_.size() > base + shown ? stack_.size() - shown : base;
    if (start > base) line << " ...";
    for (size_t i = start; i < stack_.size(); i++) {
        line << " " << toDisplayString(stack_[i]);
    }
    if (start == stack_.size()) line << " (пусто)";

    std::cerr << line.str() << "\n";
}

void VM::printStats() const {
    std::cerr << "--- статистика ---\n";
    std::cerr << "инструкций исполнено: " << instructionsExecuted_ << "\n";
    std::cerr << "сборок мусора:        " << heap_.collections() << "\n";
    std::cerr << "объектов выделено:    " << heap_.totalAllocated() << "\n";
    std::cerr << "объектов освобождено: " << heap_.totalFreed() << "\n";
    std::cerr << "объектов живо:        " << heap_.liveObjects() << "\n";
    if (options_.gcMove)
        std::cerr << "объектов перемещено:  " << heap_.totalMoved() << "\n";
    std::cerr << "байт в куче:          " << heap_.bytesAllocated() << "\n";
}

int VM::run() {
    pushFrame(program_.entry);

    for (;;) {
        Frame& f = frames_.back();
        const size_t instrIp = f.ip;
        if (instrIp >= f.fn->code.size()) fail("исполнение ушло за конец кода функции");

        const uint8_t opByte = f.fn->code[instrIp];
        if (options_.trace) printTraceLine(f, instrIp, opByte);
        if (!isKnownOpcode(opByte)) {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "0x%02X", opByte);
            fail(std::string("неизвестный опкод ") + buf);
        }

        f.ip++;
        instructionsExecuted_++;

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
                push(Value::integer(fetchI32(f)));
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
                uint16_t idx = fetchU16(f);
                if (idx >= constants_.size()) fail("индекс константы вне пула");
                push(constants_[idx]);
                break;
            }

            case Op::LOAD: {
                uint16_t idx = fetchU16(f);
                if (idx >= f.fn->numLocals) fail("чтение несуществующей локальной переменной");
                push(locals_[f.localsBase + idx]);
                break;
            }

            case Op::STORE: {
                uint16_t idx = fetchU16(f);
                if (idx >= f.fn->numLocals) fail("запись в несуществующую локальную переменную");
                locals_[f.localsBase + idx] = pop();
                break;
            }

            case Op::GLOAD: {
                uint16_t idx = fetchU16(f);
                if (idx >= globals_.size()) fail("чтение несуществующей глобальной переменной");
                push(globals_[idx]);
                break;
            }

            case Op::GSTORE: {
                uint16_t idx = fetchU16(f);
                if (idx >= globals_.size()) fail("запись в несуществующую глобальную переменную");
                globals_[idx] = pop();
                break;
            }

            case Op::ADD:
                doAdd();
                break;

            case Op::SUB:
            case Op::MUL:
            case Op::DIV:
            case Op::MOD:
                doArith(static_cast<Op>(opByte));
                break;

            case Op::NEG: {
                Value v = pop();
                const int64_t n = expectInt(v, "NEG");
                if (n == INT64_MIN) fail("NEG: переполнение int64");
                push(Value::integer(-n));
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

            case Op::JMP: {
                int32_t rel = fetchI32(f);
                long long target = static_cast<long long>(f.ip) + rel;
                if (target < 0 || static_cast<size_t>(target) >= f.fn->code.size()) {
                    fail("переход за пределы кода функции");
                }
                f.ip = static_cast<size_t>(target);
                break;
            }

            case Op::JZ:
            case Op::JNZ: {
                int32_t rel = fetchI32(f);
                const bool truthy = isTruthy(pop());
                const bool take = (static_cast<Op>(opByte) == Op::JZ) ? !truthy : truthy;
                if (take) {
                    long long target = static_cast<long long>(f.ip) + rel;
                    if (target < 0 || static_cast<size_t>(target) >= f.fn->code.size()) {
                        fail("переход за пределы кода функции");
                    }
                    f.ip = static_cast<size_t>(target);
                }
                break;
            }

            case Op::CALL: {
                uint16_t idx = fetchU16(f);
                if (idx >= program_.functions.size()) fail("вызов несуществующей функции");
                pushFrame(idx);
                break;
            }

            case Op::RET: {
                const size_t stackBase = f.stackBase;
                const size_t localsBase = f.localsBase;
                if (stack_.size() <= stackBase) fail("RET без возвращаемого значения на стеке");

                Value result = stack_.back();
                stack_.resize(stackBase);
                locals_.resize(localsBase);
                frames_.pop_back();

                if (frames_.empty()) {
                    if (options_.stats) printStats();
                    return 0;
                }
                push(result);
                break;
            }

            case Op::NEWARR: {
                Value sizeValue = pop();
                int64_t n = expectInt(sizeValue, "NEWARR");
                if (n < 0) fail("отрицательный размер массива: " + std::to_string(n));
                push(Value::object(heap_.allocArray(static_cast<size_t>(n))));
                break;
            }

            case Op::ALOAD: {
                Value idxValue = pop();
                Value arrValue = pop();
                ObjArray* arr = expectArray(arrValue, "ALOAD");
                int64_t i = expectInt(idxValue, "ALOAD");
                if (i < 0 || static_cast<size_t>(i) >= arr->items.size()) {
                    fail("индекс " + std::to_string(i) + " вне массива длины " +
                         std::to_string(arr->items.size()));
                }
                push(arr->items[static_cast<size_t>(i)]);
                break;
            }

            case Op::ASTORE: {
                Value value = pop();
                Value idxValue = pop();
                Value arrValue = pop();
                ObjArray* arr = expectArray(arrValue, "ASTORE");
                int64_t i = expectInt(idxValue, "ASTORE");
                if (i < 0 || static_cast<size_t>(i) >= arr->items.size()) {
                    fail("индекс " + std::to_string(i) + " вне массива длины " +
                         std::to_string(arr->items.size()));
                }
                arr->items[static_cast<size_t>(i)] = value;
                break;
            }

            case Op::ALEN: {
                Value v = pop();
                if (v.isRef() && v.ref != nullptr && v.ref->type == ObjType::String) {
                    // В UTF-8 пропускаем байты продолжения (10xxxxxx).
                    const std::string& text = static_cast<ObjString*>(v.ref)->data;
                    int64_t chars = 0;
                    for (unsigned char b : text) {
                        if ((b & 0xC0) != 0x80) chars++;
                    }
                    push(Value::integer(chars));
                    break;
                }
                ObjArray* arr = expectArray(v, "ALEN");
                push(Value::integer(static_cast<int64_t>(arr->items.size())));
                break;
            }

            case Op::TO_STR: {
                const std::string text = toDisplayString(peek(0));
                ObjString* s = heap_.allocString(text);
                stack_.pop_back();
                push(Value::object(s));
                break;
            }

            case Op::WEAKREF: {
                const Value& v = peek(0);
                if (!v.isRef() || v.ref == nullptr) {
                    fail("WEAKREF: слабую ссылку можно взять только на объект кучи, получено " +
                         typeNameOf(v));
                }
                ObjWeak* w = heap_.allocWeak(v);
                stack_.pop_back();
                push(Value::object(w));
                break;
            }

            case Op::WEAKGET: {
                const Value v = pop();
                if (!v.isRef() || v.ref == nullptr || v.ref->type != ObjType::Weak) {
                    fail("WEAKGET: ожидалась слабая ссылка, получено " + typeNameOf(v));
                }
                ObjWeak* w = static_cast<ObjWeak*>(v.ref);
                push(w->target == nullptr ? Value::nil() : Value::object(w->target));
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

            case Op::READ_STR: {
                std::string line;
                if (!std::getline(std::cin, line)) {
                    fail("не удалось прочитать строку со стандартного ввода");
                }
                push(Value::object(heap_.allocString(line)));
                break;
            }

            case Op::GC:
                heap_.collect();
                break;

            case Op::HALT:
                std::cout.flush();
                if (options_.stats) printStats();
                return 0;
        }
    }
}

} // namespace mvm
