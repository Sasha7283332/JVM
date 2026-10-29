#include <iostream>
#include "common.h"
#include "opcodes.h"
#include "vm.h"

int main() {
    using namespace mvm;
    Program program;
    auto emit = [&](Op op) { writeU8(program.code, static_cast<uint8_t>(op)); };
    auto number = [&](int32_t n) {
        emit(Op::PUSH_INT);
        writeI32(program.code, n);
    };

    number(10);
    number(5);
    number(2);
    emit(Op::ADD);
    emit(Op::ADD);
    emit(Op::PRINTLN);
    emit(Op::HALT);

    try {
        VM machine(program, VmOptions{});
        return machine.run();
    } catch (const VmError& error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
