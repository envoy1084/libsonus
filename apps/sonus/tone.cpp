#include "tone.hpp"
#include "exit.hpp"
#include "offline.hpp"
#include <iostream>
#include <optional>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/status.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/processing/builtins.hpp>
#include <string_view>

namespace sonus::cli
{
namespace
{
Exit fail(Exit code, std::string_view reason)
{
    std::cerr << "sonus: " << reason << '\n';
    return code;
}

std::string_view invalid_setting(Status status)
{
    switch (status)
    {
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

} // namespace

Exit render_tone(const ToneOptions &options)
{
    const auto &spec = options.render;
    if (auto result = validate(spec, options.tone); result != Status::ok)
        return fail(Exit::configuration, invalid_setting(result));
    Patch patch;
    patch.sample_rate = spec.sample_rate;
    patch.channels = spec.channels;
    patch.nodes.push_back({{"source"},
                           "sonus.oscillator.sine",
                           0,
                           {{"frequency", options.tone.frequency}, {"amplitude", options.tone.amplitude}},
                           std::nullopt});
    patch.output = {{"source"}, "out"};
    auto compiled = compile_graph(patch, builtin_catalog(), {.block_size = spec.max_block_size});
    if (!compiled.plan)
        return fail(Exit::configuration, "could not compile the reference tone");
    auto report = export_wave(compiled.plan, options.output);
    if (!report)
        return fail(report.error().exit, report.error().message);
    std::cout << "Sine " << options.tone.frequency << " Hz, gain " << options.tone.amplitude << "\nPCM16 "
              << spec.sample_rate << " Hz, " << spec.channels << " channel(s), " << report->levels.frames_written
              << " frames, " << static_cast<double>(report->levels.frames_written) / spec.sample_rate << " s\n"
              << report->levels.clipped_samples << " clipped samples\n"
              << options.output.destination << '\n';
    return Exit::success;
}
} // namespace sonus::cli
