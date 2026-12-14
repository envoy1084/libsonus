#include "offline.hpp"
#include "io/output_file.hpp"
#include <algorithm>
#include <cmath>
#include <csignal>
#include <limits>
#include <sonus/graph/render_instance.hpp>

namespace sonus::cli {
namespace {
volatile std::sig_atomic_t cancelled = 0;
FrameIndex frame_count(const OutputOptions &options, RenderSpec spec) {
  if (options.frames)
    return *options.frames;
  const double rounded = std::round(options.duration * spec.sample_rate);
  if (!std::isfinite(rounded) || rounded < 1 ||
      rounded > std::numeric_limits<std::uint32_t>::max())
    return 0;
  return static_cast<FrameIndex>(rounded);
}
} // namespace
void cancel_render(int) noexcept { cancelled = 1; }

std::expected<ExportReport, ExportFailure>
export_wave(const std::shared_ptr<const RenderPlan> &plan, const OutputOptions &options) {
  auto instance = RenderInstance::create(plan);
  if (!instance)
    return std::unexpected(ExportFailure{Exit::internal, "prepare",
                                         "could not prepare the render instance",
                                         instance.error().slot});
  const auto spec = instance->format();
  const auto frames = frame_count(options, spec);
  if (!frames || !io::Pcm16Writer::fits(spec.channels, frames))
    return std::unexpected(
        ExportFailure{Exit::configuration, "length",
                      "length must fit PCM16 RIFF and contain at least one frame"});

  std::error_code ec;
  const auto status = std::filesystem::symlink_status(options.destination, ec);
  if (std::filesystem::exists(status))
    return std::unexpected(
        ExportFailure{Exit::output, "exists", "destination already exists"});
  if (ec && ec != std::errc::no_such_file_or_directory)
    return std::unexpected(ExportFailure{Exit::output, "destination", ec.message()});

  io::OutputFile output(options.destination);
  if (!output.stream())
    return std::unexpected(
        ExportFailure{Exit::output, "create",
                      "could not create a temporary file beside the destination"});
  io::Pcm16Writer writer(output.stream());
  if (!writer.begin(spec, frames))
    return std::unexpected(
        ExportFailure{Exit::output, "header", "could not start the WAV file"});

  ExportReport report{};
  const ExportFailure interrupted{Exit::cancelled, "cancelled", "render cancelled"};
  while (instance->position() < frames) {
    if (cancelled)
      return std::unexpected(interrupted);
    report.last_block = static_cast<FrameCount>(
        std::min<FrameIndex>(spec.max_block_size, frames - instance->position()));
    auto block = instance->process(report.last_block);
    if (!block)
      return std::unexpected(ExportFailure{Exit::internal, "process",
                                           "could not render the requested block",
                                           instance->failed_slot()});
    if (auto written = writer.write(*block); !written) {
      if (written.error() == io::WriteError::nonfinite_sample)
        return std::unexpected(ExportFailure{Exit::configuration, "nonfinite",
                                             "patch produced a nonfinite sample"});
      return std::unexpected(
          ExportFailure{Exit::output, "write", "could not write WAV samples"});
    }
    ++report.blocks;
  }

  const auto levels = writer.finish();
  if (!levels || !output.close())
    return std::unexpected(ExportFailure{Exit::output, "finalize",
                                         "could not finalize and close the WAV file"});
  if (cancelled)
    return std::unexpected(interrupted);
  if (const auto error = output.publish())
    return std::unexpected(ExportFailure{Exit::output, "publish", error.message()});
  report.events = instance->event_progress();
  report.levels = *levels;
  return report;
}
} // namespace sonus::cli
