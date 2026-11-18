#pragma once

#include <cstddef>
#include "object.h"

namespace mvm {

// Объекты освобождаются при уничтожении ВМ.
class Heap {
public:
    Heap() = default;
    ~Heap();
    Heap(const Heap&) = delete;
    Heap& operator=(const Heap&) = delete;

    ObjString* allocString(const std::string& data);
    ObjArray* allocArray(size_t count);
    size_t liveObjects() const { return objectCount_; }
    size_t bytesAllocated() const { return bytes_; }

private:
    void registerObject(Obj* o, size_t size);
    Obj* objects_ = nullptr;
    size_t bytes_ = 0;
    size_t objectCount_ = 0;
};

} // namespace mvm
