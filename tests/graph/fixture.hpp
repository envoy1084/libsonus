#pragma once
#include "check.hpp"
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/patch/patch.hpp>
#include <utility>

namespace fixture
{
using namespace sonus;
inline Registry catalog()
{
    auto registry = builtin_catalog();
    auto sum = *registry.find("sonus.effect.gain");
    sum.id = "test.sum";
    sum.ports.front().fan_in = FanIn::sum;
    check(registry.add(std::move(sum)).has_value());
    return registry;
}

inline Patch diamond()
{
    Patch patch;
    patch.nodes = {{{"source"}, "sonus.oscillator.sine", 0, {{"frequency", 12000}, {"amplitude", 0.5}}, {}},
                   {{"left"}, "sonus.effect.gain", 0, {{"gain", 0.25}}, {}},
                   {{"right"}, "sonus.effect.gain", 0, {{"gain", 0.5}}, {}},
                   {{"mix"}, "test.sum", 0, {}, {}}};
    patch.connections = {{{{"source"}, "out"}, {{"left"}, "in"}},
                         {{{"source"}, "out"}, {{"right"}, "in"}},
                         {{{"right"}, "out"}, {{"mix"}, "in"}},
                         {{{"left"}, "out"}, {{"mix"}, "in"}}};
    patch.output = {{"mix"}, "out"};
    return patch;
}
} // namespace fixture
