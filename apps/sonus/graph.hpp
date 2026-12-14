#pragma once
#include "tone.hpp"
namespace sonus::cli {
[[nodiscard]] Exit graph(std::span<char *> args, bool inspect = false);
}
