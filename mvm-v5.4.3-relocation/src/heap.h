#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "object.h"
#include "value.h"

namespace mvm {

class Heap;

class GcRootSource {
public:
    virtual ~GcRootSource() = default;
    virtual void visitRoots(const std::function<void(Value&)>& visit) = 0;
};

class Heap {
public:
    Heap() = default;
    ~Heap();

    Heap(const Heap&) = delete;
    Heap& operator=(const Heap&) = delete;

    void setRootSource(GcRootSource* source) { roots_ = source; }
    void setMoving(bool enabled) { moving_ = enabled; }
    void setVerbose(bool v) { verbose_ = v; }
    void setThreshold(size_t bytes) {
        threshold_ = bytes;
        minThreshold_ = bytes;
    }
    void setEnabled(bool v) { enabled_ = v; }

    ObjString* allocString(const std::string& data);
    ObjArray* allocArray(size_t count);
    ObjWeak* allocWeak(const Value& root);

    void markValue(const Value& v);
    void markObject(Obj* o);

    void collect();

    size_t liveObjects() const { return objectCount_; }
    size_t bytesAllocated() const { return bytes_; }
    size_t collections() const { return collections_; }
    size_t totalAllocated() const { return totalAllocated_; }
    size_t totalMoved() const { return moved_; }
    size_t totalFreed() const { return totalFreed_; }

private:
    void registerObject(Obj* o, size_t size);
    void maybeCollect();
    void traceReferences();
    void clearWeakRefs();
    void sweep();
    void relocate();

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
    size_t moved_ = 0;
    bool moving_ = false;
    bool verbose_ = false;
    bool enabled_ = true;
};

} // namespace mvm
