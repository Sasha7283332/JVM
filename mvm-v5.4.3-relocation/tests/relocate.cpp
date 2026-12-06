#include "heap.h"
#include <cstdint>
#include <iostream>
#include <stdexcept>
using namespace mvm;

struct Roots : GcRootSource {
    Value a, w, text;
    void visitRoots(const std::function<void(Value&)>& visit) override {
        visit(a); visit(w); visit(text);
    }
};

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

int main() {
    Roots r;
    Heap h;
    h.setRootSource(&r);
    r.a = Value::object(h.allocArray(3));
    r.text = Value::object(h.allocString("payload"));
    r.w = Value::object(h.allocWeak(r.a));
    auto& fields = static_cast<ObjArray*>(r.a.ref)->items;
    fields[0] = r.a;
    fields[1] = fields[2] = r.text;
    h.collect();
    require(h.totalMoved() == 0, "unexpected move");
    h.setMoving(true);
    for (int i = 0; i < 10; ++i) {
        const auto a = reinterpret_cast<uintptr_t>(r.a.ref);
        const auto w = reinterpret_cast<uintptr_t>(r.w.ref);
        const auto s = reinterpret_cast<uintptr_t>(r.text.ref);
        h.collect();
        require(a != reinterpret_cast<uintptr_t>(r.a.ref), "array did not move");
        require(w != reinterpret_cast<uintptr_t>(r.w.ref), "wrapper did not move");
        require(s != reinterpret_cast<uintptr_t>(r.text.ref), "string did not move");
        const auto& v = static_cast<ObjArray*>(r.a.ref)->items;
        require(v[0].ref == r.a.ref, "cycle lost");
        require(v[1].ref == v[2].ref && v[1].ref == r.text.ref, "alias lost");
        require(static_cast<ObjString*>(v[2].ref)->data == "payload", "wrong contents");
        require(static_cast<ObjWeak*>(r.w.ref)->target == r.a.ref, "weak target lost");
    }
    require(h.totalMoved() == 30, "unexpected move count");
    r.a = r.text = Value::nil();
    h.collect();
    require(h.liveObjects() == 1 && !static_cast<ObjWeak*>(r.w.ref)->target, "dead target");
    r.w = Value::nil();
    h.collect();
    require(h.liveObjects() == 0 && h.bytesAllocated() == 0, "heap not empty");
    std::cout << "OK: 30 address changes, alias, cycle, weak reference, empty heap\n";
}
