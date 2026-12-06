#include "heap.h"

#include <cstdio>
#include <memory>
#include <unordered_map>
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

ObjWeak* Heap::allocWeak(const Value& root) {
    maybeCollect();
    ObjWeak* w = new ObjWeak();
    // После maybeCollect адрес в слоте может измениться.
    w->target = root.ref;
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

// Старые объекты остаются живы до обновления всех ссылок.
void Heap::relocate() {
    std::unordered_map<Obj*, std::unique_ptr<Obj>> copies;
    copies.reserve(objectCount_);
    for (Obj* old = objects_; old; old = old->next) {
        switch (old->type) {
            case ObjType::String:
                copies.emplace(old, std::make_unique<ObjString>(*static_cast<ObjString*>(old)));
                break;
            case ObjType::Array:
                copies.emplace(old, std::make_unique<ObjArray>(*static_cast<ObjArray*>(old)));
                break;
            case ObjType::Weak:
                copies.emplace(old, std::make_unique<ObjWeak>(*static_cast<ObjWeak*>(old)));
                break;
        }
    }

    // Общая таблица адресов сохраняет циклы и общие ссылки.
    auto rewrite = [&copies](Value& v) {
        if (v.isRef() && v.ref) v.ref = copies.at(v.ref).get();
    };
    Obj* head = nullptr;
    for (auto& pair : copies) {
        Obj* copy = pair.second.get();
        copy->next = head;
        head = copy;
        if (copy->type == ObjType::Array) {
            for (auto& v : static_cast<ObjArray*>(copy)->items) rewrite(v);
        } else if (copy->type == ObjType::Weak) {
            auto* w = static_cast<ObjWeak*>(copy);
            if (w->target) w->target = copies.at(w->target).get();
        }
    }
    roots_->visitRoots(rewrite);
    while (objects_) {
        Obj* old = objects_;
        objects_ = old->next;
        delete old;
    }
    objects_ = head;
    for (auto& pair : copies) pair.second.release(); // владелец снова Heap
    moved_ += copies.size();
}

void Heap::collect() {
    if (roots_ == nullptr) return;

    const size_t before = bytes_;
    const size_t objectsBefore = objectCount_;

    gray_.clear();
    roots_->visitRoots([this](Value& v) { markValue(v); });
    traceReferences();
    clearWeakRefs();
    sweep();
    if (moving_) relocate();

    collections_++;
    threshold_ = bytes_ * 2;
    if (threshold_ < minThreshold_) threshold_ = minThreshold_;

    if (verbose_) {
        std::cout.flush();
        if (moving_) std::fprintf(stderr, "[move] перемещено %zu объектов\n", objectCount_);
        std::fprintf(stderr,
                     "[gc] сборка %zu: объектов %zu -> %zu, байт %zu -> %zu, следующий порог %zu\n",
                     collections_, objectsBefore, objectCount_, before, bytes_, threshold_);
    }
}

} // namespace mvm
