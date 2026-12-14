#include "check.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <exception>
#include <limits>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/processing/builtins.hpp>
#include <string_view>
#include <utility>
#ifdef SONUS_TEST_CATALOG_EXPORT
#include "catalog.hpp"
#endif

namespace
{
using namespace sonus;
void rejects(NodeDescriptor node, std::string_view path)
{
    Registry registry;
    auto result = registry.add(std::move(node));
    check(!result && result.error().path == path && registry.nodes().empty());
}

void invalid_metadata_has_a_field_path(const NodeDescriptor &original)
{
    auto node = original;
    node.version = 1;
    rejects(node, "version");
    node = original;
    node.label.clear();
    rejects(node, "label");
    node = original;
    node.description.clear();
    rejects(node, "description");
    node = original;
    node.ports.front().label.clear();
    rejects(node, "ports[0].label");
    node = original;
    node.ports.push_back(node.ports.front());
    rejects(node, "ports[1].id");
    node = original;
    node.parameters.push_back(node.parameters.front());
    rejects(node, "parameters[2].id");
    node = original;
    auto &frequency = node.parameters.front();
    frequency.label.clear();
    rejects(node, "parameters[0].label");
    frequency = original.parameters.front();
    frequency.description.clear();
    rejects(node, "parameters[0].description");
    frequency = original.parameters.front();
    frequency.range.minimum = -std::numeric_limits<double>::infinity();
    rejects(node, "parameters[0].range.minimum");
    frequency = original.parameters.front();
    frequency.editor.maximum = frequency.default_value - 1;
    rejects(node, "parameters[0].editor");
    frequency = original.parameters.front();
    frequency.choices = {"off", "on"};
    rejects(node, "parameters[0].choices");
    frequency = original.parameters.front();
    frequency.range.maximum = std::numeric_limits<double>::quiet_NaN();
    rejects(node, "parameters[0].range.maximum");
    frequency = original.parameters.front();
    frequency.unit = Unit::unspecified;
    rejects(node, "parameters[0].unit");
    frequency = original.parameters.front();
    frequency.default_value = 0;
    rejects(node, "parameters[0].default");
    frequency = original.parameters.front();
    frequency.range.min_inclusive = true;
    frequency.editor.minimum = 0;
    rejects(node, "parameters[0].editor.minimum");
    frequency = original.parameters.front();
    frequency.type = ParameterType::enumeration;
    frequency.editor = frequency.range = {0, 2};
    frequency.default_value = 1;
    frequency.scale = Scale::linear;
    frequency.unit = Unit::unitless;
    rejects(node, "parameters[0].choices");
    frequency.choices = {"off", "low", "low"};
    rejects(node, "parameters[0].choices");
    frequency.choices = {"off", "low", "high"};
    frequency.smoothing = Smoothing::linear;
    rejects(node, "parameters[0].smoothing");
    frequency.smoothing = Smoothing::none;
    check(frequency.denormalize(0.8) == 2 && !frequency.accepts(0.5));
    node.validate_settings = nullptr;
    check(Registry{}.add(node).has_value());
    frequency.update = UpdateRate::prepare;
    frequency.automatable = true;
    rejects(node, "parameters[0].update");
    node = original;
    node.ports[0].min_channels = 0;
    rejects(node, "ports[0].channels");
    node = original;
    node.ports[0].fan_in = FanIn::sum;
    rejects(node, "ports[0].fan_in");
    node = original;
    node.id = "bad..id";
    rejects(node, "id");
}

void frequency_tracks_render_rate(const NodeDescriptor &sine)
{
    const auto &frequency = sine.parameters.front();
    check(frequency.accepts(440) && frequency.accepts(1) && !frequency.normalize(1));
    check(!frequency.accepts(0) && !frequency.accepts(192000));
    auto middle = frequency.denormalize(0.5);
    check(middle && std::abs(*middle - 632.455532) < 1e-6);
    auto position = frequency.normalize(440);
    auto value = frequency.denormalize(position.value_or(-1));
    check(value && std::abs(*value - 440) < 1e-9);
    check(!frequency.denormalize(1.01));
    auto processor = make_sine({24000, 0.1});
    for (auto rate : {48000U, 96000U})
    {
        RenderSpec spec{rate, 2, 64};
        const auto status = sine.check_settings(spec, std::array{24000., 0.1});
        check(status == processor->prepare(spec));
        check(status == (rate == 48000 ? Status::invalid_frequency : Status::ok));
    }
    check(sine.check_settings({48000, 2, 512}, std::array{440.}) == Status::invalid_parameter);
}

void registration_order_does_not_change_discovery(const Registry &catalog)
{
    Registry reversed;
    for (auto it = catalog.nodes().rbegin(); it != catalog.nodes().rend(); ++it)
        check(reversed.add(*it).has_value());
    check(reversed.nodes().front().id == "sonus.effect.gain");
    check(!reversed.find("missing"));
    auto duplicate = reversed.add(catalog.nodes().front());
    check(!duplicate && duplicate.error().path == "id");
    const auto &gain = reversed.nodes().front();
    check(gain.parameters.front().normalize(1) == 0.25);
    check(gain.check_settings({48000, 1, 8}, std::array{4.}) == Status::ok);
    check(gain.check_settings({48000, 1, 8}, std::array{4.1}) == Status::invalid_parameter);
#ifdef SONUS_TEST_CATALOG_EXPORT
    check(cli::catalog_json(reversed.nodes()) == cli::catalog_json(catalog.nodes()));
#endif
}
} // namespace
int main()
try
{
    auto catalog = sonus::builtin_catalog();
    auto *sine = catalog.find("sonus.oscillator.sine");
    check(sine != nullptr);
    invalid_metadata_has_a_field_path(*sine);
    frequency_tracks_render_rate(*sine);
    registration_order_does_not_change_discovery(catalog);
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
