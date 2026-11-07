#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace mvm {

struct Constant {
    int64_t intValue = 0;

    static Constant makeInt(int64_t v) {
        Constant c;
        c.intValue = v;
        return c;
    }
};

struct Program {
    std::vector<Constant> constants;
    std::vector<uint8_t> code;
    std::vector<std::string> localNames;
    std::vector<std::string> globalNames;
    uint16_t numLocals = 0;
    uint16_t numGlobals = 0;
};

} // namespace mvm
