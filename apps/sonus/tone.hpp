#pragma once

#include <sonus/processing/builtins.hpp>

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace sonus::cli {
enum class Exit {
  success = 0,
  internal = 1,
  arguments = 2,
  configuration = 3,
  output = 4,
  cancelled = 130
};

struct ToneOptions {
  RenderSpec render{48'000, 2, 512};
  SineSettings tone{};
  std::optional<FrameIndex> frames;
  double duration{1};
  std::filesystem::path destination;
};

[[nodiscard]] std::expected<ToneOptions, std::string> parse_tone(std::span<char *> args);
[[nodiscard]] Exit render_tone(const ToneOptions &options);
void cancel_render(int signal) noexcept;
} // namespace sonus::cli
