#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <sonus/catalog/registry.hpp>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/render_instance.hpp>
#include <sonus/patch/reader.hpp>
#include <sonus/patch/writer.hpp>
#include <string_view>

// NOLINTNEXTLINE(readability-identifier-naming) libFuzzer's C entry point.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *bytes, std::size_t size)
{
    using namespace sonus;
    static const auto registry = builtin_catalog();
    constexpr PatchLimits limits{
        .bytes = 65536, .depth = 20, .values = 4096, .nodes = 32, .connections = 64, .events = 128};
    if (size > limits.bytes)
        return 0;
    auto patch = read_patch(std::string_view(reinterpret_cast<const char *>(bytes), size), registry, limits);
    if (!patch)
        return 0;
    // Canonical JSON can be larger than the original bounded input.
    if (auto encoded = write_patch(*patch, registry))
    {
        auto reopened = read_patch(*encoded, registry);
        if (!reopened || *reopened != *patch)
            std::abort();
    }
    auto compiled = compile_graph(
        *patch, registry,
        {.block_size = 17, .limits = {.scratch_bytes = 1048576, .points = 256, .sources = 32, .routes = 64}});
    if (compiled.plan)
    {
        auto player = RenderInstance::create(compiled.plan);
        if (player)
        {
            const auto result = player->process(17);
            if (result && result->frames() != 17)
                std::abort();
        }
    }
    return 0;
}
