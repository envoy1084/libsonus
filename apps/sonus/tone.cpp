#include "tone.hpp"
#include "io/output_file.hpp"
#include "io/pcm16_writer.hpp"

#include <sonus/audio/prepared_buffer.hpp>

#include <cmath>
#include <csignal>
#include <iostream>
#include <limits>
#include <string_view>

namespace sonus::cli {
namespace {
volatile std::sig_atomic_t cancelled = 0;

Exit fail(Exit code, std::string_view reason) {
  std::cerr << "sonus: " << reason << '\n';
  return code;
}

std::string_view invalid_setting(Status status) {
  switch (status) {
  case Status::invalid_sample_rate:
    return "--rate must be between 8000 and 384000 Hz";
  case Status::invalid_channel_count:
    return "--channels must be 1 or 2";
  case Status::invalid_block_size:
    return "--block-size must be between 1 and 1048576";
  case Status::invalid_frequency:
    return "--frequency must be positive and below half the sample rate";
  case Status::invalid_amplitude:
    return "--gain must be between 0 and 1";
  default:
    return "invalid tone configuration";
  }
}

std::optional<FrameIndex> frame_count(const ToneOptions &options) {
  if (options.frames)
    return options.frames;
  const double rounded = std::round(options.duration * options.render.sample_rate);
  // No RIFF payload can contain more than 2^32 frames, even in mono.
  if (!std::isfinite(rounded) || rounded < 1 ||
      rounded > std::numeric_limits<std::uint32_t>::max())
    return std::nullopt;
  return static_cast<FrameIndex>(rounded);
}
} // namespace

void cancel_render(int) noexcept { cancelled = 1; }

Exit render_tone(const ToneOptions &options) {
  const auto &spec = options.render;
  auto tone = make_sine(options.tone);
  if (auto result = tone->prepare(spec); result != Status::ok)
    return fail(Exit::configuration, invalid_setting(result));
  const auto frames = frame_count(options);
  if (!frames || !*frames || !io::Pcm16Writer::fits(spec.channels, *frames))
    return fail(Exit::configuration,
                "length must fit PCM16 RIFF and contain at least one frame");

  std::error_code ec;
  const auto status = std::filesystem::symlink_status(options.destination, ec);
  if (std::filesystem::exists(status))
    return fail(Exit::output, "destination already exists");
  if (ec && ec != std::errc::no_such_file_or_directory)
    return fail(Exit::output, ec.message());

  auto buffer = PreparedBuffer::create(spec);
  if (!buffer)
    return fail(Exit::internal, "could not allocate the audio buffer");
  io::OutputFile output(options.destination);
  if (!output.stream())
    return fail(Exit::output, "could not create a temporary file beside the destination");
  io::Pcm16Writer writer(output.stream());
  if (!writer.begin(spec, *frames))
    return fail(Exit::output, "could not start the WAV file");

  auto remaining = *frames;
  while (remaining > 0) {
    if (cancelled)
      return fail(Exit::cancelled, "render cancelled");
    const auto count =
        static_cast<FrameCount>(std::min<FrameIndex>(spec.max_block_size, remaining));
    auto block = buffer->block().subblock(0, count);
    if (!block || tone->process({*frames - remaining, *block}) != Status::ok)
      return fail(Exit::internal, "could not render the requested block");
    if (!writer.write(block->read()))
      return fail(Exit::output, "could not write WAV samples");
    remaining -= count;
  }

  const auto report = writer.finish();
  if (!report || !output.close())
    return fail(Exit::output, "could not finalize and close the WAV file");
  if (cancelled)
    return fail(Exit::cancelled, "render cancelled");
  if (const auto error = output.publish())
    return fail(Exit::output, error.message());

  std::cout << "Sine " << options.tone.frequency << " Hz, gain " << options.tone.amplitude
            << "\nPCM16 " << spec.sample_rate << " Hz, " << spec.channels << " channel(s), "
            << report->frames_written << " frames, "
            << static_cast<double>(report->frames_written) / spec.sample_rate << " s\n"
            << report->clipped_samples << " clipped samples\n"
            << options.destination << '\n';
  return Exit::success;
}
} // namespace sonus::cli
