#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "program.h"

namespace mvm {

constexpr uint8_t kMagic[4] = {'M', 'V', 'M', 0x01};
constexpr uint16_t kFormatVersion = 1;

std::vector<uint8_t> serializeProgram(const Program& program);
Program parseProgram(const std::vector<uint8_t>& bytes);

std::vector<uint8_t> readFileBytes(const std::string& path);
void writeFileBytes(const std::string& path, const std::vector<uint8_t>& bytes);
std::string readFileText(const std::string& path);

Program loadProgramFromFile(const std::string& path);

} // namespace mvm
