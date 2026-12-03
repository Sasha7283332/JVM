#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "object.h"
#include "value.h"

namespace mvm {

class Heap;

class GcRootSource {
public:
    virtual ~GcRootSource() = default;
    virtual void traceRoots(Heap& heap) = 0;
};

class Heap {
public:
    Heap() = default;
    ~Heap();

    Heap(const Heap&) = delete;
    Heap& operator=(const Heap&) = delete;

    void setRootSource(GcRootSource* source) { roots_ = source; }
    void setVerbose(bool v) { verbose_ = v; }
    void setThreshold(size_t bytes) {
        threshold_ = bytes;
        minThreshold_ = bytes;
    }
    void setEnabled(bool v) { enabled_ = v; }

    ObjString* allocString(const std::string& data);
    ObjArray* allocArray(size_t count);
    ObjWeak* allocWeak(Obj* target);

    void markValue(const Value& v);
    void markObject(Obj* o);

    void collect();

    size_t liveObjects() const { return objectCount_; }
    size_t bytesAllocated() const { return bytes_; }
    size_t collections() const { return collections_; }
    size_t totalAllocated() const { return totalAllocated_; }
    size_t totalFreed() const { return totalFreed_; }

private:
    void registerObject(Obj* o, size_t size);
    void maybeCollect();
    void traceReferences();
    void clearWeakRefs();
    void sweep();

    Obj* objects_ = nullptr;
    std::vector<Obj*> gray_;
    GcRootSource* roots_ = nullptr;

    size_t bytes_ = 0;
    size_t objectCount_ = 0;
    size_t threshold_ = 64 * 1024;
    size_t minThreshold_ = 64 * 1024;
    size_t collections_ = 0;
    size_t totalAllocated_ = 0;
    size_t totalFreed_ = 0;
    bool verbose_ = false;
    bool enabled_ = true;
};

} // namespace mvm
