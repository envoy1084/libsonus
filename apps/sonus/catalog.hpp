#pragma once
#include "tone.hpp"
#include <sonus/catalog/registry.hpp>

namespace sonus::cli {
[[nodiscard]] Exit catalog(std::span<char *> args);
[[nodiscard]] std::string catalog_json(std::span<const NodeDescriptor> nodes);
} // namespace sonus::cli
