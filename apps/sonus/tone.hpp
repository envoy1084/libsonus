#pragma once
#include "exit.hpp"
#include "offline.hpp"
#include <sonus/core/render_spec.hpp>

#include <expected>
#include <sonus/processing/builtins.hpp>

#include <span>
#include <string>

namespace sonus::cli
{
struct ToneOptions
{
    RenderSpec render{48'000, 2, 512};
    SineSettings tone{};
    OutputOptions output;
};

[[nodiscard]] std::expected<ToneOptions, std::string> parse_tone(std::span<char *> args);
[[nodiscard]] Exit render_tone(const ToneOptions &options);
} // namespace sonus::cli
