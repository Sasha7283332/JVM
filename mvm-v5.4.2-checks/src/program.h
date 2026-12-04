#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace mvm {

enum class ConstTag : uint8_t { Int = 0, Str = 1 };

struct Constant {
    ConstTag tag = ConstTag::Int;
    int64_t intValue = 0;
    std::string strValue;

    static Constant makeInt(int64_t v) {
        Constant c;
        c.tag = ConstTag::Int;
        c.intValue = v;
        return c;
    }

    static Constant makeStr(const std::string& s) {
        Constant c;
        c.tag = ConstTag::Str;
        c.strValue = s;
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
