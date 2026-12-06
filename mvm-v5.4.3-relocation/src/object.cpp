#include "object.h"

namespace mvm {

const char* objTypeName(ObjType t) {
    switch (t) {
        case ObjType::String: return "string";
        case ObjType::Array:  return "array";
        case ObjType::Weak:   return "weak";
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
        case ObjType::Weak:
            return sizeof(ObjWeak);
    }
    return sizeof(Obj);
}

} // namespace mvm
