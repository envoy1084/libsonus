#pragma once
#include <cstddef>
#include <map>
#include <optional>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/types.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <string_view>
#include <vector>

namespace sonus
{
struct GraphLimits
{
    std::size_t nodes{1024};
    std::size_t connections{4096};
    std::size_t operations{1024};
    std::size_t scratch_bytes{67108864};
    std::size_t events{65536};
    std::size_t diagnostics{64};
    std::size_t lanes{1024};
    std::size_t points{65536};
    std::size_t sources{1024};
    std::size_t routes{4096};
    std::size_t trace_entries{4096};
    std::size_t simultaneous_events{256};
    std::size_t events_per_block{4096};
    std::size_t event_frames_per_block{1024};
};
enum class BufferMode
{
    reuse,
    unique
};
struct GraphOptions
{
    FrameCount block_size{512};
    GraphLimits limits{};
    BufferMode buffers{BufferMode::reuse};
    std::map<std::string, double> macro_values{};
    std::optional<FrameIndex> trace_frame{};
};
enum class Severity
{
    error,
    warning
};
struct GraphDiagnostic
{
    PatchDiagnostic issue;
    std::string suggestion;
    Severity severity{Severity::error};
    std::string endpoint{};
    std::string related_path{};
    std::vector<std::string> cycle{};
};
struct GraphReport
{
    std::vector<GraphDiagnostic> diagnostics;
    std::size_t errors{};
    std::size_t warnings{};
    std::size_t operations{};
    std::size_t events{};
    std::size_t scratch_bytes{};
    [[nodiscard]] bool valid() const noexcept
    {
        return errors == 0;
    }
    [[nodiscard]] bool truncated() const noexcept
    {
        return errors + warnings > diagnostics.size();
    }
};
[[nodiscard]] GraphReport validate_graph(const Patch &patch, const Registry &registry, GraphOptions options = {});
[[nodiscard]] std::string_view diagnostic_code(PatchError error) noexcept;
} // namespace sonus
