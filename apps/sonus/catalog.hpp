#pragma once
#include "exit.hpp"
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <span>
#include <string>

namespace sonus::cli
{
[[nodiscard]] Exit catalog(std::span<char *> args);
[[nodiscard]] std::string catalog_json(std::span<const NodeDescriptor> nodes);
} // namespace sonus::cli
