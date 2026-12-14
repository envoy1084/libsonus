#pragma once
#include "exit.hpp"
#include "io/pcm16_writer.hpp"
#include <cstddef>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/timeline/transport.hpp>
#include <string>
#include <string_view>

namespace sonus::cli
{
struct OutputOptions
{
    std::optional<FrameIndex> frames;
    double duration{1};
    std::optional<FrameIndex> start;
    std::optional<LoopRegion> loop;
    std::filesystem::path destination;
};
struct ExportReport
{
    io::WriteReport levels;
    EventProgress events{};
    TransportPosition final_position{};
    FrameIndex blocks{};
    FrameCount last_block{};
};
struct ExportFailure
{
    Exit exit;
    std::string_view code;
    std::string message;
    std::optional<std::size_t> slot{};
};
[[nodiscard]] std::expected<ExportReport, ExportFailure> export_wave(const std::shared_ptr<const RenderPlan> &plan,
                                                                     const OutputOptions &options);
void cancel_render(int signal) noexcept;
} // namespace sonus::cli
