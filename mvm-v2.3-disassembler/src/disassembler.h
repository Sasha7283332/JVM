#pragma once

#include <cstddef>
#include <iosfwd>
#include <string>

#include "program.h"

namespace mvm {

std::string formatInstruction(const Program& program, size_t offset);

void disassembleProgram(const Program& program, std::ostream& out);

} // namespace mvm
