#include "value.h"

#include "object.h"
#include <vector>
#include <algorithm>

namespace mvm {

const char* typeName(ValueType t) {
    switch (t) {
        case ValueType::Nil:  return "nil";
        case ValueType::Int:  return "int";
        case ValueType::Bool: return "bool";
        case ValueType::Ref:  return "ref";
    }
    return "???";
}

std::string typeNameOf(const Value& v) {
    if (v.type != ValueType::Ref) return typeName(v.type);
    if (v.ref == nullptr) return "ref(null)";
    return objTypeName(v.ref->type);
}

bool isTruthy(const Value& v) {
    switch (v.type) {
        case ValueType::Nil:  return false;
        case ValueType::Bool: return v.num != 0;
        case ValueType::Int:  return v.num != 0;
        case ValueType::Ref:  return v.ref != nullptr;
    }
    return false;
}

bool valuesEqual(const Value& a, const Value& b) {
    if (a.type == ValueType::Int && b.type == ValueType::Int) return a.num == b.num;
    if (a.type == ValueType::Bool && b.type == ValueType::Bool) return a.num == b.num;
    if (a.type == ValueType::Nil && b.type == ValueType::Nil) return true;
    if (a.type == ValueType::Ref && b.type == ValueType::Ref) {
        if (a.ref == b.ref) return true;
        if (a.ref == nullptr || b.ref == nullptr) return false;
        if (a.ref->type == ObjType::String && b.ref->type == ObjType::String) {
            return static_cast<const ObjString*>(a.ref)->data ==
                   static_cast<const ObjString*>(b.ref)->data;
        }
        return false;
    }
    return false;
}

static std::string display(const Value& v, std::vector<const Obj*>& path) {
    switch (v.type) {
        case ValueType::Nil:  return "nil";
        case ValueType::Bool: return v.num != 0 ? "true" : "false";
        case ValueType::Int:  return std::to_string(v.num);
        case ValueType::Ref:  break;
    }
    if (v.ref == nullptr) return "null";
    if (v.ref->type == ObjType::String) return static_cast<const ObjString*>(v.ref)->data;
    if (v.ref->type == ObjType::Weak) {
        const ObjWeak* w = static_cast<const ObjWeak*>(v.ref);
        return w->target == nullptr ? "<слабая ссылка: объект собран>" : "<слабая ссылка>";
    }

    const ObjArray* arr = static_cast<const ObjArray*>(v.ref);
    // Цикл образует только повторная ссылка на текущем пути.
    if (std::find(path.begin(), path.end(), arr) != path.end()) return "<цикл>";
    if (path.size() >= 128) return "<глубина>";
    path.push_back(arr);
    std::string out = "[";
    for (size_t i = 0; i < arr->items.size(); i++) {
        if (i > 0) out += ", ";
        out += display(arr->items[i], path);
    }
    path.pop_back();
    out += "]";
    return out;
}

std::string toDisplayString(const Value& v) {
    std::vector<const Obj*> path;
    return display(v, path);
}

} // namespace mvm
