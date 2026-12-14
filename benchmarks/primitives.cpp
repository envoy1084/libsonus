#include "primitives.hpp"
#include <algorithm>
#include <array>
#include <benchmark/benchmark.h>
#include <cstdint>
#include <cstdlib>
#include <sonus/audio/audio_block.hpp>
#include <sonus/audio/prepared_buffer.hpp>
#include <sonus/automation/smoothing.hpp>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/processing/builtins.hpp>
#include <sonus/processing/processor.hpp>
#include <span>
#include <vector>

namespace
{
using namespace sonus;
enum class Operation
{
    gain,
    automated,
    sine,
    clear,
    copy
};
void primitive(benchmark::State &state, Operation op)
{
    const auto frames = static_cast<FrameCount>(state.range(0));
    const RenderSpec spec{48000, 2, frames};
    auto src = PreparedBuffer::create(spec).value();
    auto dst = PreparedBuffer::create(spec).value();
    const auto input = src.block();
    auto output = dst.block();
    for (ChannelCount ch = 0; ch < spec.channels; ++ch)
        std::ranges::fill(*input.channel(ch), 0.375F);
    auto processor = op == Operation::sine ? make_sine() : make_gain({0.73});
    if (processor->prepare(spec) != Status::ok)
        std::abort();
    const std::array inputs{input.read()};
    std::vector<double> levels(frames, 0.73);
    const ParameterBlock gain{0, levels};
    ProcessContext context{0, output};
    if (op != Operation::sine)
        context.inputs = inputs;
    if (op == Operation::automated)
        context.parameters = std::span(&gain, 1);
    for (auto iteration : state)
    {
        (void)iteration;
        if (op == Operation::clear)
            output.clear();
        else if (op == Operation::copy)
        {
            for (ChannelCount ch = 0; ch < spec.channels; ++ch)
                std::ranges::copy(*input.channel(ch), output.channel(ch)->begin());
        }
        else if (processor->process(context) != Status::ok)
            std::abort();
        benchmark::ClobberMemory();
    }
    const auto samples = state.iterations() * frames * spec.channels;
    const auto planes = op == Operation::sine || op == Operation::clear ? 1 : 2;
    const auto controls = op == Operation::automated ? state.iterations() * frames * 8 : 0;
    state.SetItemsProcessed(samples);
    state.SetBytesProcessed(samples * planes * 4 + controls);
}
void smooth(benchmark::State &state, Smoothing mode)
{
    const auto frames = static_cast<FrameCount>(state.range(0));
    Smoother smoother;
    std::vector<double> output(frames);
    for (auto iteration : state)
    {
        (void)iteration;
        smoother.reset(0);
        if (smoother.retarget({1, {mode, frames}}) != Status::ok)
            std::abort();
        for (auto &value : output)
            value = smoother.next();
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * frames);
}
} // namespace
void register_primitives()
{
    const auto sizes = [](auto *entry) { entry->Arg(32)->Arg(128)->Arg(257)->Arg(512)->Arg(4096)->MinTime(0.025); };
    sizes(benchmark::RegisterBenchmark("primitive/gain", primitive, Operation::gain));
    sizes(benchmark::RegisterBenchmark("primitive/automated", primitive, Operation::automated));
    sizes(benchmark::RegisterBenchmark("primitive/sine", primitive, Operation::sine));
    sizes(benchmark::RegisterBenchmark("primitive/clear", primitive, Operation::clear));
    sizes(benchmark::RegisterBenchmark("primitive/copy", primitive, Operation::copy));
    sizes(benchmark::RegisterBenchmark("primitive/linear", smooth, Smoothing::linear));
    sizes(benchmark::RegisterBenchmark("primitive/exponential", smooth, Smoothing::exponential));
}
