#pragma once
#include <cstddef>
#include <expected>
#include <filesystem>
#include <sonus/catalog/registry.hpp>
#include <sonus/patch/patch.hpp>
#include <string>
#include <string_view>

namespace sonus
{
struct PatchLimits
{
    std::size_t bytes{1048576};
    std::size_t depth{32};
    std::size_t string_bytes{16384};
    std::size_t values{32768};
    std::size_t nodes{1024};
    std::size_t connections{4096};
    std::size_t events{65536};
};

enum class PatchError
{
    syntax,
    duplicate_key,
    limit,
    invalid_number,
    invalid_field,
    unsupported_version,
    duplicate_node,
    unknown_processor,
    unsupported_revision,
    unknown_parameter,
    invalid_parameter,
    invalid_endpoint,
    io,
    missing_input,
    multiple_input_drivers,
    duplicate_connection,
    unreachable_node,
    incompatible_channels,
    incompatible_kind,
    graph_cycle,
    unsupported_layout,
    operation_limit,
    event_limit,
    scratch_limit,
    size_overflow,
    unknown_event_target,
    unsupported_update,
    event_density,
    event_frame
};

struct PatchDiagnostic
{
    PatchError code;
    std::string path;
    std::string message;
};

template <class T> using PatchResult = std::expected<T, PatchDiagnostic>;

[[nodiscard]] PatchResult<Patch> read_patch(std::string_view document, const Registry &registry,
                                            PatchLimits limits = {});
[[nodiscard]] PatchResult<Patch> load_patch(const std::filesystem::path &file, const Registry &registry,
                                            PatchLimits limits = {});
} // namespace sonus
