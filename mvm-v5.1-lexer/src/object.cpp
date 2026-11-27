#include "object.h"

namespace mvm {

const char* objTypeName(ObjType t) {
    switch (t) {
        case ObjType::String: return "string";
        case ObjType::Array:  return "array";
    }
    return "???";
}

size_t objSizeInBytes(const Obj* o) {
    if (o == nullptr) return 0;
    switch (o->type) {
        case ObjType::String: {
            const ObjString* s = static_cast<const ObjString*>(o);
            return sizeof(ObjString) + s->data.size();
        }
        case ObjType::Array: {
            const ObjArray* a = static_cast<const ObjArray*>(o);
            return sizeof(ObjArray) + a->items.size() * sizeof(Value);
        }
    }
    return sizeof(Obj);
}

} // namespace mvm
