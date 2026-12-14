#include "identifier.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <optional>
#include <set>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/core/render_spec.hpp>
#include <string>
#include <string_view>
#include <utility>

namespace sonus
{
namespace
{
using Issue = std::optional<DescriptorError>;
Issue parameter_issue(const ParameterDescriptor &p)
{
    if (p.label.empty())
        return DescriptorError{"label", "missing label"};
    if (p.description.empty())
        return DescriptorError{"description", "missing description"};
    if (p.unit == Unit::unspecified)
        return DescriptorError{"unit", "specify a unit or unitless"};
    const auto &r = p.range;
    if (!std::isfinite(r.minimum))
        return DescriptorError{"range.minimum", "must be finite"};
    if (!std::isfinite(r.maximum) || r.maximum <= r.minimum)
        return DescriptorError{"range.maximum", "expected finite increasing limits"};
    if (p.type != ParameterType::real && (!r.min_inclusive || !r.max_inclusive || std::trunc(r.minimum) != r.minimum ||
                                          std::trunc(r.maximum) != r.maximum))
        return DescriptorError{"range", "discrete values require closed integer limits"};
    if (p.type == ParameterType::enumeration)
    {
        std::set<std::string_view> choices;
        for (const auto &choice : p.choices)
            if (!detail::identifier(choice) || !choices.insert(choice).second)
                return DescriptorError{"choices", "expected unique choice IDs"};
        if (p.choices.empty() || r.minimum != 0 || r.maximum != static_cast<double>(p.choices.size() - 1))
            return DescriptorError{"choices", "expected zero-based choices matching the range"};
    }
    else if (!p.choices.empty())
        return DescriptorError{"choices", "only enumerations have choices"};
    if (p.type == ParameterType::boolean && (r.minimum != 0 || r.maximum != 1))
        return DescriptorError{"range", "boolean limits are 0 and 1"};
    if (!p.accepts(p.default_value))
        return DescriptorError{"default", "outside domain"};
    const auto &e = p.editor;
    if (!e.min_inclusive || !e.max_inclusive || !p.accepts(e.minimum) || !p.accepts(e.maximum) ||
        e.minimum >= e.maximum || !e.contains(p.default_value))
        return DescriptorError{"editor", "expected a closed subrange containing the default"};
    if (p.scale == Scale::logarithmic && (e.minimum <= 0 || !(std::log(e.maximum) > std::log(e.minimum))))
        return DescriptorError{"editor.minimum", "log mapping needs distinct positive endpoints"};
    if (p.scale == Scale::linear && !std::isfinite(e.maximum - e.minimum))
        return DescriptorError{"editor", "linear span overflow"};
    if (p.update == UpdateRate::prepare && (p.automatable || p.modulatable || p.smoothing != Smoothing::none))
        return DescriptorError{"update", "prepare-only controls cannot change during processing"};
    if (p.type != ParameterType::real && p.smoothing != Smoothing::none)
        return DescriptorError{"smoothing", "discrete controls cannot be smoothed"};
    return {};
}

Issue port_issue(const PortDescriptor &p)
{
    if (p.label.empty())
        return DescriptorError{"label", "missing label"};
    if (p.kind == PortKind::audio)
    {
        if (!p.min_channels || p.max_channels < p.min_channels || p.max_channels > max_channels)
            return DescriptorError{"channels", "unsupported audio channel range"};
    }
    else if (p.min_channels || p.max_channels)
        return DescriptorError{"channels", "non-audio ports use zero channels"};
    if (p.fan_in != FanIn::single &&
        (p.direction != Direction::input || (p.kind == PortKind::event) != (p.fan_in == FanIn::merge)))
        return DescriptorError{"fan_in", "incompatible direction or port kind"};
    return {};
}

template <class T> Issue inspect(std::string_view field, const std::vector<T> &entries, Issue (*check)(const T &))
{
    std::set<std::string_view> ids;
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        const auto &entry = entries[i];
        std::string prefix = std::string(field) + "[" + std::to_string(i) + "].";
        if (!detail::identifier(entry.id) || !ids.insert(entry.id).second)
            return DescriptorError{prefix + "id", "invalid or duplicate ID"};
        if (auto issue = check(entry))
        {
            issue->path = prefix + issue->path;
            return issue;
        }
    }
    return {};
}
} // namespace

std::expected<void, DescriptorError> Registry::add(NodeDescriptor node)
{
    if (!detail::identifier(node.id, true) || find(node.id))
        return std::unexpected(DescriptorError{"id", "invalid or duplicate node ID"});
    if (node.version != 0)
        return std::unexpected(DescriptorError{"version", "expected processor version 0"});
    if (node.label.empty())
        return std::unexpected(DescriptorError{"label", "missing label"});
    if (node.description.empty())
        return std::unexpected(DescriptorError{"description", "missing description"});
    if (auto error = inspect("ports", node.ports, port_issue))
        return std::unexpected(*error);
    if (auto error = inspect("parameters", node.parameters, parameter_issue))
        return std::unexpected(*error);
    const auto position = std::ranges::lower_bound(nodes_, node.id, {}, &NodeDescriptor::id);
    nodes_.insert(position, std::move(node));
    return {};
}

const NodeDescriptor *Registry::find(std::string_view id) const noexcept
{
    auto it = std::ranges::lower_bound(nodes_, id, {}, &NodeDescriptor::id);
    return it != nodes_.end() && it->id == id ? &*it : nullptr;
}
} // namespace sonus
