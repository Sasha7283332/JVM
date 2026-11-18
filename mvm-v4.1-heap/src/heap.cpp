#include "heap.h"

namespace mvm {

Heap::~Heap() {
    Obj* o = objects_;
    while (o != nullptr) {
        Obj* next = o->next;
        delete o;
        o = next;
    }
}

void Heap::registerObject(Obj* o, size_t size) {
    o->next = objects_;
    objects_ = o;
    bytes_ += size;
    objectCount_++;
}

ObjString* Heap::allocString(const std::string& data) {
    ObjString* s = new ObjString();
    s->data = data;
    registerObject(s, objSizeInBytes(s));
    return s;
}

ObjArray* Heap::allocArray(size_t count) {
    ObjArray* a = new ObjArray();
    a->items.assign(count, Value::nil());
    registerObject(a, objSizeInBytes(a));
    return a;
}

} // namespace mvm
