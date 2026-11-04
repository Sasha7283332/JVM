#include "value.h"

namespace mvm {

const char* typeName(ValueType t) {
    switch (t) {
        case ValueType::Nil:  return "nil";
        case ValueType::Int:  return "int";
        case ValueType::Bool: return "bool";
    }
    return "???";
}

std::string typeNameOf(const Value& v) {
    return typeName(v.type);
}

bool isTruthy(const Value& v) {
    switch (v.type) {
        case ValueType::Nil:  return false;
        case ValueType::Bool: return v.num != 0;
        case ValueType::Int:  return v.num != 0;
    }
    return false;
}

bool valuesEqual(const Value& a, const Value& b) {
    if (a.type == ValueType::Nil && b.type == ValueType::Nil) return true;
    if (a.type != b.type) return false;
    return a.num == b.num;
}

std::string toDisplayString(const Value& v) {
    switch (v.type) {
        case ValueType::Nil:  return "nil";
        case ValueType::Bool: return v.num != 0 ? "true" : "false";
        case ValueType::Int:  return std::to_string(v.num);
    }
    return "???";
}

} // namespace mvm
