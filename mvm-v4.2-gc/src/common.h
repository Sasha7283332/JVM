#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace mvm {

class VmError : public std::runtime_error {
public:
    explicit VmError(const std::string& msg) : std::runtime_error(msg) {}
};

class LoadError : public std::runtime_error {
public:
    explicit LoadError(const std::string& msg) : std::runtime_error(msg) {}
};

class SourceError : public std::runtime_error {
public:
    SourceError(int line, const std::string& msg)
        : std::runtime_error("строка " + std::to_string(line) + ": " + msg), line(line) {}
    int line;
};

// Порядок байтов в .mvb — little-endian.

inline void writeU8(std::vector<uint8_t>& out, uint8_t v) {
    out.push_back(v);
}

inline void writeU16(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

inline void writeU32(std::vector<uint8_t>& out, uint32_t v) {
    for (int i = 0; i < 4; i++) out.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
}

inline void writeI32(std::vector<uint8_t>& out, int32_t v) {
    writeU32(out, static_cast<uint32_t>(v));
}

inline void writeI64(std::vector<uint8_t>& out, int64_t v) {
    uint64_t u = static_cast<uint64_t>(v);
    for (int i = 0; i < 8; i++) out.push_back(static_cast<uint8_t>((u >> (8 * i)) & 0xFF));
}

inline uint16_t readU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline uint32_t readU32(const uint8_t* p) {
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) v |= static_cast<uint32_t>(p[i]) << (8 * i);
    return v;
}

inline int32_t readI32(const uint8_t* p) {
    return static_cast<int32_t>(readU32(p));
}

inline int64_t readI64(const uint8_t* p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v |= static_cast<uint64_t>(p[i]) << (8 * i);
    return static_cast<int64_t>(v);
}

} // namespace mvm
