#pragma once

#include <cstdint>
#include <string>

namespace mvm {

enum class ValueType : uint8_t { Nil, Int };

struct Value {
    ValueType type = ValueType::Nil;
    int64_t num = 0;

    static Value nil() { return Value{}; }

    static Value integer(int64_t v) {
        Value x;
        x.type = ValueType::Int;
        x.num = v;
        return x;
    }

    bool isNil() const { return type == ValueType::Nil; }
    bool isInt() const { return type == ValueType::Int; }
};

const char* typeName(ValueType t);
std::string typeNameOf(const Value& v);

std::string toDisplayString(const Value& v);

} // namespace mvm
