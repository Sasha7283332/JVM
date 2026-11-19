#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "value.h"

namespace mvm {

enum class ObjType : uint8_t { String, Array };

struct Obj {
    ObjType type;
    bool marked = false;
    Obj* next = nullptr;
    virtual ~Obj() = default;
};

struct ObjString : Obj {
    std::string data;
    ObjString() { type = ObjType::String; }
};

struct ObjArray : Obj {
    std::vector<Value> items;
    ObjArray() { type = ObjType::Array; }
};

const char* objTypeName(ObjType t);
size_t objSizeInBytes(const Obj* o);

} // namespace mvm
