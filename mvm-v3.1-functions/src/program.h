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

struct Function {
    std::string name;
    uint16_t arity = 0;
    uint16_t numLocals = 0;   // включая параметры
    std::vector<uint8_t> code;
    std::vector<std::string> localNames;
};

struct Program {
    std::vector<Constant> constants;
    std::vector<Function> functions;
    std::vector<std::string> globalNames;
    uint16_t numGlobals = 0;
    uint16_t entry = 0;

    int findFunction(const std::string& name) const {
        for (size_t i = 0; i < functions.size(); i++) {
            if (functions[i].name == name) return static_cast<int>(i);
        }
        return -1;
    }
};

} // namespace mvm
