#include "../catalog/identifier.hpp"
#include "document.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <sonus/core/types.hpp>
#include <sonus/modulation/routing.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <string_view>
#include <utility>

namespace sonus::patch_detail
{
namespace
{
using namespace std::string_view_literals;
constexpr std::array kinds{"constant"sv, "sine"sv, "triangle"sv, "sample_hold"sv};
constexpr std::array modes{"replace"sv, "add"sv, "multiply"sv};
constexpr std::array mappings{"linear"sv, "logarithmic"sv};
constexpr std::array polarities{"unipolar"sv, "bipolar"sv};
constexpr std::array policies{"reject"sv, "clamp"sv};

struct Entry
{
    const Json &object;
    std::string path;
    [[noreturn]] void invalid(std::string_view key) const
    {
        reject(PatchError::invalid_field, child(path, key), "Invalid or missing control field");
    }
    std::string string(std::string_view key, bool optional = false) const
    {
        if (!object.contains(key))
        {
            if (optional)
                return {};
            invalid(key);
        }
        if (!object.at(key).is_string())
            invalid(key);
        return object.at(key).get<std::string>();
    }
    std::string id(std::string_view key) const
    {
        auto name = string(key);
        if (!detail::identifier(name))
            invalid(key);
        return name;
    }
    double number(std::string_view key, double fallback) const
    {
        if (!object.contains(key))
            return fallback;
        const auto &value = object.at(key);
        if (!value.is_number() || !std::isfinite(value.get<double>()))
            invalid(key);
        return value.get<double>();
    }
    template <class E, std::size_t N>
    E choice(std::string_view key, const std::array<std::string_view, N> &options, E fallback) const
    {
        if (!object.contains(key))
            return fallback;
        const auto name = string(key);
        for (std::size_t i = 0; i < N; ++i)
            if (options[i] == name)
                return static_cast<E>(i);
        invalid(key);
    }
};
template <class F>
void entries(const Json &root, std::string_view name, std::initializer_list<std::string_view> allowed, F read)
{
    if (!root.contains(name))
        return;
    const auto &list = root.at(name);
    if (!list.is_array() || list.size() > 4096)
        reject(PatchError::invalid_field, child("", name), "Expected at most 4096 entries");
    for (std::size_t i = 0; i < list.size(); ++i)
    {
        Entry e{list.at(i), child("", name) + "/" + std::to_string(i)};
        if (!e.object.is_object())
            reject(PatchError::invalid_field, e.path, "Expected an object");
        for (const auto &item : e.object.items())
            if (std::ranges::find(allowed, item.key()) == allowed.end())
                e.invalid(item.key());
        read(e);
    }
}
template <class E, std::size_t N> std::string_view name_of(E value, const std::array<std::string_view, N> &options)
{
    const auto i = static_cast<std::size_t>(value);
    if (i >= N)
        reject(PatchError::invalid_field, "/routes", "Invalid control enumeration");
    return options[i];
}
} // namespace
void decode_modulation(Patch &patch, const Json &root)
{
    entries(root, "macros", {"id", "label", "description", "unit", "minimum", "maximum", "default", "value"},
            [&](const Entry &e) {
                Macro macro{e.id("id"),
                            e.string("label", true),
                            e.string("description", true),
                            e.string("unit", true),
                            e.number("minimum", 0),
                            e.number("maximum", 1),
                            e.number("default", 0)};
                if (e.object.contains("value"))
                    macro.value = e.number("value", 0);
                patch.macros.push_back(std::move(macro));
            });
    entries(root, "controls", {"id", "type", "rate", "phase", "period", "value"}, [&](const Entry &e) {
        if (!e.object.contains("type"))
            e.invalid("type");
        const auto kind = e.choice("type", kinds, SourceKind::constant);
        const bool lfo = kind == SourceKind::sine || kind == SourceKind::triangle;
        if (!lfo && (e.object.contains("rate") || e.object.contains("phase")))
            e.invalid("rate");
        if (kind != SourceKind::constant && e.object.contains("value"))
            e.invalid("value");
        if ((kind == SourceKind::sample_hold) != e.object.contains("period"))
            e.invalid("period");
        const auto period = e.number("period", 1);
        if (period < 1 || period > UINT32_MAX || std::trunc(period) != period)
            e.invalid("period");
        patch.controls.push_back({e.id("id"), kind, e.number("value", 0), e.number("rate", 1), e.number("phase", 0),
                                  static_cast<FrameCount>(period)});
    });
    entries(
        root, "routes",
        {"id", "source", "target", "mode", "mapping", "minimum", "maximum", "depth", "offset", "polarity", "policy"},
        [&](const Entry &e) {
            const auto mode = e.choice("mode", modes, e.object.contains("mapping") ? Combine::replace : Combine::add);
            if (mode != Combine::replace &&
                (e.object.contains("mapping") || e.object.contains("minimum") || e.object.contains("maximum")))
                e.invalid("mapping");
            if (mode == Combine::replace &&
                (e.object.contains("depth") || e.object.contains("offset") || e.object.contains("polarity")))
                e.invalid("mode");
            patch.routes.push_back({e.id("id"), e.id("source"), e.string("target"), mode,
                                    e.choice("mapping", mappings, Mapping::linear), e.number("minimum", 0),
                                    e.number("maximum", 1), e.number("depth", 1), e.number("offset", 0),
                                    e.choice("polarity", polarities, Polarity::unipolar),
                                    e.choice("policy", policies, RangePolicy::reject)});
        });
}
void encode_modulation(const Patch &patch, Json &root)
{
    if (patch.macros.size() > 4096 || patch.controls.size() > 4096 || patch.routes.size() > 4096)
        reject(PatchError::limit, "", "Too many control entries");
    for (const auto &m : patch.macros)
    {
        Json item = {{"id", m.id},           {"label", m.label},     {"description", m.description}, {"unit", m.unit},
                     {"minimum", m.minimum}, {"maximum", m.maximum}, {"default", m.default_value}};
        if (m.value)
            item["value"] = *m.value;
        root["macros"].push_back(std::move(item));
    }
    for (const auto &c : patch.controls)
    {
        Json item = {{"id", c.id}, {"type", name_of(c.kind, kinds)}};
        if (c.kind == SourceKind::constant)
            item["value"] = c.value;
        else if (c.kind == SourceKind::sample_hold)
            item["period"] = c.period;
        else
        {
            item["rate"] = c.rate;
            item["phase"] = c.phase;
        }
        root["controls"].push_back(std::move(item));
    }
    for (const auto &r : patch.routes)
    {
        Json item = {{"id", r.id},
                     {"source", r.source},
                     {"target", r.target},
                     {"mode", name_of(r.mode, modes)},
                     {"policy", name_of(r.policy, policies)}};
        if (r.mode == Combine::replace)
        {
            item["minimum"] = r.minimum;
            item["maximum"] = r.maximum;
            item["mapping"] = name_of(r.mapping, mappings);
        }
        else
        {
            item["depth"] = r.depth;
            item["offset"] = r.offset;
            item["polarity"] = name_of(r.polarity, polarities);
        }
        root["routes"].push_back(std::move(item));
    }
}
} // namespace sonus::patch_detail
