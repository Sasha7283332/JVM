#include "opcodes.h"

#include <array>
#include <cctype>

namespace mvm {
namespace {

struct OpInfo {
    const char* name = nullptr;
    OperandKind operand = OperandKind::None;
    bool known = false;
};

const std::array<OpInfo, 256>& table() {
    static const std::array<OpInfo, 256> t = [] {
        std::array<OpInfo, 256> a{};
#define X(name, code, kind) a[code] = OpInfo{#name, kind, true};
        MVM_OPCODE_LIST(X)
#undef X
        return a;
    }();
    return t;
}

std::string toLower(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

} // namespace

bool isKnownOpcode(uint8_t code) {
    return table()[code].known;
}

const char* opcodeName(uint8_t code) {
    const OpInfo& info = table()[code];
    return info.known ? info.name : "???";
}

OperandKind opcodeOperand(uint8_t code) {
    return table()[code].operand;
}

size_t instructionSize(uint8_t code) {
    return 1 + operandSize(table()[code].operand);
}

bool lookupOpcode(const std::string& name, uint8_t& out) {
    const std::string want = toLower(name);
    const auto& t = table();
    for (size_t i = 0; i < t.size(); i++) {
        if (!t[i].known) continue;
        if (toLower(t[i].name) == want) {
            out = static_cast<uint8_t>(i);
            return true;
        }
    }
    return false;
}

} // namespace mvm
