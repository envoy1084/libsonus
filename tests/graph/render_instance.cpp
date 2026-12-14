#include "check.hpp"
#include "fixture.hpp"
#include <cstdio>
#include <exception>
#include <memory>
#include <new>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/processing/builtins.hpp>
#include <sonus/processing/processor.hpp>
#include <span>
#include <stdexcept>
#include <utility>

namespace
{
using namespace fixture;
void independent_instances_restart_and_ignore_empty_work()
{
    auto compiled = compile_graph(diamond(), catalog(), {.block_size = 4});
    auto first = RenderInstance::create(compiled.plan).value();
    auto other = RenderInstance::create(std::move(compiled.plan)).value();
    check(first.format().channels == 2 && first.format().max_block_size == 4);
    auto one = first.process(1).value();
    check((*one.channel(0))[0] == 0);
    auto empty = first.process(0).value();
    check(empty.frames() == 0 && first.position() == 1);
    auto invalid = first.process(5);
    check(!invalid && invalid.error() == Status::invalid_block_size);
    auto peak = first.process(1).value();
    check((*peak.channel(0))[0] == 0.375F);
    check(other.process(3).has_value());
    check((*peak.channel(0))[0] == 0.375F);
    first.reset();
    check(first.position() == 0 && other.position() == 3);
    auto next = other.process(1).value();
    check((*next.channel(0))[0] == -0.375F);
    auto start = first.process(2).value();
    check((*start.channel(0))[0] == 0 && (*start.channel(0))[1] == 0.375F);
}

void summed_inputs_follow_event_offsets()
{
    auto patch = diamond();
    patch.events = {{1, {"left"}, "gain", 0.5}, {3, {"right"}, "gain", 0.25}};
    const auto plan = compile_graph(patch, catalog(), {.block_size = 4}).plan;
    auto player = RenderInstance::create(plan, true).value();
    auto output = player.process(4).value();
    for (ChannelCount ch = 0; ch < 2; ++ch)
    {
        const auto samples = output.channel(ch).value();
        check(samples[0] == 0 && samples[1] == 0.5F && samples[3] == -0.375F);
    }
}

class Fault final : public Processor
{
  public:
    Fault() : Processor(gain_info)
    {
        ++live;
    }
    ~Fault() override
    {
        --live;
    }
    static inline int live{};

  private:
    Status configure(RenderSpec spec) noexcept override
    {
        return spec.channels == 1 ? Status::invalid_parameter : Status::ok;
    }
    void restart() noexcept override
    {
    }
    Status render_block(ProcessContext context) noexcept override
    {
        context.output.clear();
        return context.origin == 2 ? Status::invalid_gain : Status::ok;
    }
};

Compilation monitored_source(ProcessorFactory factory, ChannelCount channels)
{
    auto registry = builtin_catalog();
    auto tap = *registry.find("sonus.effect.gain");
    tap.id = "test.tap";
    tap.execution.required_side_effect = true;
    tap.execution.create = factory;
    check(registry.add(tap).has_value());
    auto patch = diamond();
    patch.nodes.resize(2);
    patch.nodes[1].type = tap.id;
    patch.connections.resize(1);
    patch.output.node.value = "source";
    patch.channels = channels;
    return compile_graph(patch, registry);
}

void factory_failures_include_the_offending_slot()
{
    auto missing = RenderInstance::create({});
    check(!missing && missing.error().status == Status::unprepared && !missing.error().slot);
    auto fails = [](ProcessorFactory factory, Status expected) {
        auto result = RenderInstance::create(monitored_source(factory, 2).plan);
        check(!result && result.error().slot == 1 && result.error().status == expected);
    };
    fails([](std::span<const double>) -> std::unique_ptr<Processor> { return {}; }, Status::factory_failed);
    fails([](std::span<const double>) -> std::unique_ptr<Processor> { throw std::bad_alloc{}; },
          Status::allocation_failed);
    fails([](std::span<const double>) -> std::unique_ptr<Processor> { throw std::runtime_error("host failure"); },
          Status::factory_failed);
}
void failed_step_requires_reset_and_preserves_position()
{
    auto factory = [](std::span<const double>) -> std::unique_ptr<Processor> { return std::make_unique<Fault>(); };
    auto mono = RenderInstance::create(monitored_source(factory, 1).plan);
    check(!mono && mono.error().status == Status::invalid_parameter && mono.error().slot == 1 && Fault::live == 0);
    auto wrong = RenderInstance::create(monitored_source([](std::span<const double>) { return make_sine(); }, 2).plan);
    check(!wrong && wrong.error().status == Status::incompatible_processor);
    auto instance = RenderInstance::create(monitored_source(factory, 2).plan, true).value();
    auto block = instance.process(2).value();
    check((*block.channel(0))[1] == 0.5F);
    auto failed = instance.process(1);
    check(!failed && failed.error() == Status::invalid_gain && instance.failed_slot() == 1);
    auto retry = instance.process(1);
    check(!retry && retry.error() == Status::reset_required && instance.position() == 2);
    instance.reset();
    auto restarted = instance.process(2).value();
    check(!instance.failed_slot() && (*restarted.channel(0))[1] == 0.5F);
}
} // namespace
int main()
try
{
    independent_instances_restart_and_ignore_empty_work();
    summed_inputs_follow_event_offsets();
    factory_failures_include_the_offending_slot();
    failed_step_requires_reset_and_preserves_position();
    check(Fault::live == 0);
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
