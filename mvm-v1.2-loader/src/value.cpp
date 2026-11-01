#include "value.h"

namespace mvm {

const char* typeName(ValueType t) {
    switch (t) {
        case ValueType::Nil: return "nil";
        case ValueType::Int: return "int";
    }
    return "???";
}

std::string typeNameOf(const Value& v) {
    return typeName(v.type);
}

std::string toDisplayString(const Value& v) {
    switch (v.type) {
        case ValueType::Nil: return "nil";
        case ValueType::Int: return std::to_string(v.num);
    }
    return "???";
}

} // namespace mvm
