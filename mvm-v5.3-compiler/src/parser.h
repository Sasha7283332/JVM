#pragma once

#include <string>

#include "ast.h"

namespace mvm {

Module parseModule(const std::string& source);

} // namespace mvm
