#include <exception>
#include <sonus/audio/audio_block.hpp>
#include <sonus/audio/prepared_buffer.hpp>
#include <sonus/automation/smoothing.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/status.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <sonus/patch/writer.hpp>
#include <sonus/processing/builtins.hpp>
#include <sonus/random/stream.hpp>
#include <sonus/timeline/transport.hpp>
#include <sonus/version.hpp>

#include <iostream>

int main(int argc, char **argv)
try
{
    const auto version = sonus::version();
    std::cout << version << '\n';
    if (argc != 2 || version != argv[1])
        return 1;
    auto registry = sonus::builtin_catalog();
    sonus::Smoother control;
    control.reset(0.25);
    if (control.next() != 0.25)
        return 1;
    sonus::Patch patch;
    if (sonus::RandomStream({0}).uint32({0}) != 0x6627e8d5U)
        return 1;
    patch.nodes.push_back({{"source"}, "sonus.oscillator.sine", 0, {}, {}});
    patch.output = {{"source"}, "out"};
    auto document = sonus::write_patch(patch, registry);
    if (!document || !sonus::read_patch(*document, registry))
        return 1;
    auto compiled = sonus::compile_graph(patch, registry);
    if (!compiled.plan || compiled.report.operations != 1)
        return 1;
    auto instance = sonus::RenderInstance::create(compiled.plan);
    if (!instance || !instance->process(17) || instance->position() != 17)
        return 1;
    auto player = sonus::Transport::create(compiled.plan);
    if (!player || player->seek(7) != sonus::Status::ok)
        return 1;
    auto buffer = sonus::PreparedBuffer::create({48'000, 2, 512});
    if (!buffer)
        return 1;
    auto output = buffer->block();
    auto sine = sonus::make_sine();
    if (sine->prepare({48000, 2, 512}) != sonus::Status::ok || sine->process({0, output}) != sonus::Status::ok ||
        (*output.channel(0))[1] <= 0)
        return 1;
    return sonus::validate_io(output.read(), output) == sonus::Status::ok ? 0 : 1;
}
catch (const std::exception &error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
