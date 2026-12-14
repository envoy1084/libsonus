#include "offline.hpp"
#include "exit.hpp"
#include "io/output_file.hpp"
#include "io/pcm16_writer.hpp"
#include <algorithm>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <limits>
#include <memory>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/timeline/transport.hpp>
#include <system_error>

namespace sonus::cli
{
namespace
{
volatile std::sig_atomic_t cancelled = 0;
FrameIndex frame_count(const OutputOptions &options, RenderSpec spec)
{
    if (options.frames)
        return *options.frames;
    const double rounded = std::round(options.duration * spec.sample_rate);
    if (!std::isfinite(rounded) || rounded < 1 || rounded > std::numeric_limits<std::uint32_t>::max())
        return 0;
    return static_cast<FrameIndex>(rounded);
}
} // namespace
void cancel_render(int) noexcept
{
    cancelled = 1;
}

std::expected<ExportReport, ExportFailure> export_wave(const std::shared_ptr<const RenderPlan> &plan,
                                                       const OutputOptions &options)
{
    auto instance = Transport::create(plan, {.cancelled = []() noexcept { return cancelled != 0; }});
    if (!instance)
        return std::unexpected(
            ExportFailure{Exit::internal, "prepare", "could not prepare the render instance", instance.error().slot});
    const auto spec = instance->format();
    const auto frames = frame_count(options, spec);
    if (!frames || !io::Pcm16Writer::fits(spec.channels, frames))
        return std::unexpected(
            ExportFailure{Exit::configuration, "length", "length must fit PCM16 RIFF and contain at least one frame"});

    const auto start = options.start.value_or(options.loop ? options.loop->start : 0);
    if (instance->set_loop(options.loop) != Status::ok || (options.loop && start >= options.loop->end))
        return std::unexpected(
            ExportFailure{Exit::configuration, "loop", "loop start and playback start must precede loop end"});
    if (!options.loop && start > UINT64_MAX - frames)
        return std::unexpected(ExportFailure{Exit::configuration, "position", "requested range exceeds frame clock"});

    std::error_code ec;
    const auto status = std::filesystem::symlink_status(options.destination, ec);
    if (std::filesystem::exists(status))
        return std::unexpected(ExportFailure{Exit::output, "exists", "destination already exists"});
    if (ec && ec != std::errc::no_such_file_or_directory)
        return std::unexpected(ExportFailure{Exit::output, "destination", ec.message()});

    io::OutputFile output(options.destination);
    if (!output.stream())
        return std::unexpected(
            ExportFailure{Exit::output, "create", "could not create a temporary file beside the destination"});
    io::Pcm16Writer writer(output.stream());
    if (!writer.begin(spec, frames))
        return std::unexpected(ExportFailure{Exit::output, "header", "could not start the WAV file"});

    ExportReport report{};
    const ExportFailure interrupted{Exit::cancelled, "cancelled", "render cancelled"};
    if (start)
    {
        auto seek_status = instance->seek(start);
        if (seek_status == Status::cancelled)
            return std::unexpected(interrupted);
        if (seek_status != Status::ok)
            return std::unexpected(ExportFailure{Exit::internal, "seek", "could not reconstruct the requested position",
                                                 instance->failed_slot()});
    }
    instance->play();
    while (instance->position().rendered_frames < frames)
    {
        if (cancelled)
            return std::unexpected(interrupted);
        report.last_block = static_cast<FrameCount>(
            std::min<FrameIndex>(spec.max_block_size, frames - instance->position().rendered_frames));
        auto block = instance->process(report.last_block);
        if (!block && block.error() == Status::cancelled)
            return std::unexpected(interrupted);
        if (!block && block.error() == Status::wrap_limit)
            return std::unexpected(
                ExportFailure{Exit::configuration, "wrap_limit", "too many loop wraps, reduce --block-size"});
        if (!block)
            return std::unexpected(ExportFailure{Exit::internal, "process", "could not render the requested block",
                                                 instance->failed_slot()});
        if (auto written = writer.write(*block); !written)
        {
            if (written.error() == io::WriteError::nonfinite_sample)
                return std::unexpected(
                    ExportFailure{Exit::configuration, "nonfinite", "patch produced a nonfinite sample"});
            return std::unexpected(ExportFailure{Exit::output, "write", "could not write WAV samples"});
        }
        ++report.blocks;
    }

    const auto levels = writer.finish();
    if (!levels || !output.close())
        return std::unexpected(ExportFailure{Exit::output, "finalize", "could not finalize and close the WAV file"});
    if (cancelled)
        return std::unexpected(interrupted);
    if (const auto error = output.publish())
        return std::unexpected(ExportFailure{Exit::output, "publish", error.message()});
    report.final_position = instance->position();
    report.events = instance->event_progress();
    report.levels = *levels;
    return report;
}
} // namespace sonus::cli
