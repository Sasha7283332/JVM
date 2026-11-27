#pragma once

#include <cstddef>
#include <iosfwd>
#include <string>

#include "program.h"

namespace mvm {

std::string formatInstruction(const Program& program, const Function& fn, size_t offset);

std::string quoteString(const std::string& s);

void disassembleFunction(const Program& program, const Function& fn, std::ostream& out);
void disassembleProgram(const Program& program, std::ostream& out);

} // namespace mvm
