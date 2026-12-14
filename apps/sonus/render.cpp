#include "exit.hpp"
#include "graph.hpp"
#include "inspect.hpp"
#include "io/pcm16_writer.hpp"
#include "offline.hpp"
#include <sonus/catalog/registry.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/patch/reader.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <nlohmann/json.hpp>
#include <sonus/version.hpp>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace sonus::cli
{
namespace
{
using Json = nlohmann::json;

Json audio_levels(const io::WriteReport &report, ChannelCount channels)
{
    double peak = 0;
    double squares = 0;
    Json levels = Json::array();
    const double frames = static_cast<double>(report.frames_written);
    for (ChannelCount i = 0; i < channels; ++i)
    {
        const auto &channel = report.channels[i];
        peak = std::max(peak, channel.peak);
        squares += channel.sum_squares;
        levels.push_back({{"peak", channel.peak}, {"rms", std::sqrt(channel.sum_squares / frames)}});
    }
    return {{"peak", peak},
            {"peak_dbfs", peak == 0 ? Json(nullptr) : Json(20 * std::log10(peak))},
            {"rms", std::sqrt(squares / (frames * channels))},
            {"clipped_samples", report.clipped_samples},
            {"channels", std::move(levels)}};
}

Exit emit(const Json &report, Exit status)
{
    std::cout << report.dump(-1, ' ', false, Json::error_handler_t::replace) << '\n';
    return std::cout ? status : Exit::output;
}
} // namespace

Exit render(std::span<char *> args)
{
    const bool json = std::ranges::find(args, std::string_view("--json")) != args.end();
    Json result = {{"engine_version", version()}, {"success", false}};
    auto fail = [&](const ExportFailure &failure) {
        if (!json)
        {
            std::cerr << "sonus: " << failure.message << '\n';
            return failure.exit;
        }
        result["error"] = {{"code", failure.code}, {"message", failure.message}};
        if (failure.slot)
            result["error"]["slot"] = *failure.slot;
        return emit(result, failure.exit);
    };
    GraphRequest request;
    OutputOptions output;
    if (args.empty() || !*args.front() || std::string_view(args.front()).starts_with("--") ||
        !parse_graph(request, args.subspan(1), &output))
        return fail({Exit::arguments, "arguments",
                     "expected render FILE --out FILE and valid options. Try sonus render --help"});

    result["source"] = args.front();
    result["destination"] = output.destination.string();
    auto catalog = builtin_catalog();
    auto loaded = load_patch(args.front(), catalog);
    Compilation compiled;
    auto &graph = compiled.report;
    if (!loaded)
    {
        graph.errors = 1;
        graph.diagnostics.push_back({loaded.error(), "Correct the patch at the reported path."});
    }
    else
    {
        const auto &patch = *loaded;
        result["schema_version"] = patch.version;
        result["seed"] = std::to_string(patch.seed);
        result["format"] = {{"sample_rate", patch.sample_rate}, {"channels", patch.channels}, {"encoding", "pcm16"}};
        compiled = compile_graph(patch, catalog, request.options);
    }
    const bool accepted = compiled.plan && (!request.strict || !graph.warnings);
    result["graph"] = describe_graph(graph, accepted);
    result["graph"]["scratch_bytes"] = graph.scratch_bytes;
    result["graph"]["buffer_mode"] = request.options.buffers == BufferMode::unique ? "unique" : "reuse";
    if (!json)
    {
        for (const auto &d : graph.diagnostics)
            std::cerr << diagnostic_code(d.issue.code) << " " << d.issue.path << " " << d.issue.message << ". "
                      << d.suggestion << '\n';
        if (graph.truncated())
            std::cerr << "Additional diagnostics omitted\n";
    }
    if (!loaded)
        return fail({loaded.error().code == PatchError::io ? Exit::output : Exit::configuration, "load",
                     "could not load patch"});
    if (!compiled.plan)
        return fail({Exit::configuration, "graph", "invalid graph"});
    if (!accepted)
        return fail({Exit::configuration, "strict", "warnings rejected by --strict"});

    auto report = export_wave(compiled.plan, output);
    if (!report)
        return fail(report.error());
    const auto &patch = *loaded;
    const auto frames = report->levels.frames_written;
    const double seconds = static_cast<double>(frames) / patch.sample_rate;
    auto audio = audio_levels(report->levels, patch.channels);
    if (json)
    {
        result["success"] = true;
        result["render"] = {{"frames", frames},
                            {"duration_seconds", seconds},
                            {"block_capacity", request.options.block_size},
                            {"blocks", report->blocks},
                            {"last_block_frames", report->last_block}};
        result["timeline"] = {{"scheduled_events", patch.events.size()},
                              {"applied_events", report->events.applied},
                              {"pending_events", report->events.pending},
                              {"processing_splits", report->events.splits}};
        const auto pos = report->final_position;
        result["transport"] = {{"project_frame", std::to_string(pos.project_frame)},
                               {"rendered_frames", pos.rendered_frames},
                               {"generation", pos.generation},
                               {"wraps", pos.wraps}};
        result["control_saturations"] = report->events.saturations;
        result["macro_overrides"] = request.options.macro_values;
        result["audio"] = std::move(audio);
        return emit(result, Exit::success);
    }
    std::cout << "libsonus " << version() << "  " << args.front() << " (schema " << patch.version << ", seed "
              << patch.seed << ")\n";
    std::cout << "PCM16 " << patch.sample_rate << " Hz, " << patch.channels << " channel(s), " << frames << " frames, "
              << seconds << " s\n"
              << report->blocks << " blocks of up to " << request.options.block_size << ", final block "
              << report->last_block << " frames\n"
              << report->events.applied << " events applied, " << report->events.pending << " pending, "
              << report->events.splits << " event splits\n"
              << report->events.saturations << " control saturations\n"
              << report->final_position.wraps << " wraps, next project frame " << report->final_position.project_frame
              << '\n'
              << graph.operations << " operations, " << graph.scratch_bytes << " scratch bytes ("
              << result["graph"]["buffer_mode"].get<std::string>() << "), " << graph.warnings << " warnings\n"
              << "Before PCM conversion: peak " << audio["peak"] << ", RMS " << audio["rms"] << ", "
              << report->levels.clipped_samples << " clipped samples\n"
              << output.destination << '\n';
    return std::cout ? Exit::success : Exit::output;
}
} // namespace sonus::cli
