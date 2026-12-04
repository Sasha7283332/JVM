#pragma once

#include <cstdint>
#include <string>

namespace mvm {

struct Obj;

enum class ValueType : uint8_t { Nil, Int, Bool, Ref };

struct Value {
    ValueType type = ValueType::Nil;
    int64_t num = 0;      // Int и Bool
    Obj* ref = nullptr;

    static Value nil() { return Value{}; }

    static Value integer(int64_t v) {
        Value x;
        x.type = ValueType::Int;
        x.num = v;
        return x;
    }

    static Value boolean(bool b) {
        Value x;
        x.type = ValueType::Bool;
        x.num = b ? 1 : 0;
        return x;
    }

    static Value object(Obj* o) {
        Value x;
        x.type = ValueType::Ref;
        x.ref = o;
        return x;
    }

    bool isNil() const { return type == ValueType::Nil; }
    bool isInt() const { return type == ValueType::Int; }
    bool isBool() const { return type == ValueType::Bool; }
    bool isRef() const { return type == ValueType::Ref; }
};

const char* typeName(ValueType t);
std::string typeNameOf(const Value& v);

bool isTruthy(const Value& v);

bool valuesEqual(const Value& a, const Value& b);

std::string toDisplayString(const Value& v);

} // namespace mvm
