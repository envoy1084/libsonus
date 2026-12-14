#pragma once
#include <filesystem>
#include <sonus/catalog/registry.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <string>

namespace sonus
{
// Control-thread operations. Saving replaces an existing file after a successful close.
[[nodiscard]] PatchResult<std::string> write_patch(const Patch &patch, const Registry &registry,
                                                   PatchLimits limits = {});
[[nodiscard]] PatchResult<void> save_patch(const std::filesystem::path &file, const Patch &patch,
                                           const Registry &registry, PatchLimits limits = {});
} // namespace sonus
