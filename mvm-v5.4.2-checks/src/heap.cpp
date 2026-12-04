#include "heap.h"

#include <cstdio>
#include <memory>
#include <iostream>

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
    totalAllocated_++;
}

ObjString* Heap::allocString(const std::string& data) {
    maybeCollect();
    auto s = std::make_unique<ObjString>();
    s->data = data;
    registerObject(s.get(), objSizeInBytes(s.get()));
    return s.release();
}

ObjArray* Heap::allocArray(size_t count) {
    maybeCollect();
    auto a = std::make_unique<ObjArray>();
    a->items.assign(count, Value::nil());
    registerObject(a.get(), objSizeInBytes(a.get()));
    return a.release();
}

void Heap::maybeCollect() {
    if (!enabled_ || roots_ == nullptr) return;
    if (bytes_ < threshold_) return;
    collect();
}

ObjWeak* Heap::allocWeak(Obj* target) {
    maybeCollect();
    ObjWeak* w = new ObjWeak();
    w->target = target;
    registerObject(w, objSizeInBytes(w));
    return w;
}

void Heap::markValue(const Value& v) {
    if (v.type == ValueType::Ref) markObject(v.ref);
}

void Heap::markObject(Obj* o) {
    if (o == nullptr || o->marked) return;
    o->marked = true;
    if (o->type == ObjType::Array) gray_.push_back(o);
}

void Heap::traceReferences() {
    while (!gray_.empty()) {
        Obj* o = gray_.back();
        gray_.pop_back();
        if (o->type != ObjType::Array) continue;
        ObjArray* arr = static_cast<ObjArray*>(o);
        for (const Value& v : arr->items) markValue(v);
    }
}

// Цели слабых ссылок проверяются после пометки, до удаления объектов.
void Heap::clearWeakRefs() {
    for (Obj* o = objects_; o != nullptr; o = o->next) {
        if (o->type != ObjType::Weak) continue;
        ObjWeak* w = static_cast<ObjWeak*>(o);
        if (w->target != nullptr && !w->target->marked) w->target = nullptr;
    }
}

void Heap::sweep() {
    Obj** link = &objects_;
    Obj* o = objects_;
    while (o != nullptr) {
        Obj* next = o->next;
        if (o->marked) {
            o->marked = false;
            link = &o->next;
        } else {
            *link = next;
            bytes_ -= objSizeInBytes(o);
            objectCount_--;
            totalFreed_++;
            delete o;
        }
        o = next;
    }
}

void Heap::collect() {
    if (roots_ == nullptr) return;

    const size_t before = bytes_;
    const size_t objectsBefore = objectCount_;

    gray_.clear();
    roots_->traceRoots(*this);
    traceReferences();
    clearWeakRefs();
    sweep();

    collections_++;
    threshold_ = bytes_ * 2;
    if (threshold_ < minThreshold_) threshold_ = minThreshold_;

    if (verbose_) {
        std::cout.flush();
        std::fprintf(stderr,
                     "[gc] сборка %zu: объектов %zu -> %zu, байт %zu -> %zu, следующий порог %zu\n",
                     collections_, objectsBefore, objectCount_, before, bytes_, threshold_);
    }
}

} // namespace mvm
