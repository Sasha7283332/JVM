#pragma once

#include <cstddef>
#include <iosfwd>
#include <string>

#include "program.h"

namespace mvm {

std::string formatInstruction(const Program& program, const Function& fn, size_t offset);

void disassembleFunction(const Program& program, const Function& fn, std::ostream& out);
void disassembleProgram(const Program& program, std::ostream& out);

} // namespace mvm
