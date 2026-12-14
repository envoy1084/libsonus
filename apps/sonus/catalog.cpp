#include "catalog.hpp"
#include "exit.hpp"
#include <array>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <span>
#include <sstream>
#include <string>
#include <string_view>

namespace sonus::cli
{
namespace
{
using namespace std::string_view_literals;
constexpr std::array kinds{"audio"sv, "control"sv, "event"sv};
constexpr std::array directions{"input"sv, "output"sv};
constexpr std::array policies{"single"sv, "sum"sv, "merge"sv};
constexpr std::array types{"real"sv, "integer"sv, "boolean"sv, "enum"sv};
constexpr std::array units{"unspecified"sv, "unitless"sv, "Hz"sv, "linear_gain"sv};
constexpr std::array scales{"linear"sv, "logarithmic"sv};
constexpr std::array rates{"prepare"sv, "block"sv, "sample"sv};
constexpr std::array smoothing{"none"sv, "linear"sv, "exponential"sv};

template <class Enum, std::size_t N> std::string_view name(Enum value, const std::array<std::string_view, N> &labels)
{
    return labels.at(static_cast<std::size_t>(value));
}

std::string quote(std::string_view text)
{
    constexpr std::string_view hex = "0123456789abcdef";
    std::string result = "\"";
    for (char ch : text)
    {
        auto byte = static_cast<unsigned char>(ch);
        if (byte < 32)
        {
            result += "\\u00";
            result += hex[byte / 16U];
            result += hex[byte % 16U];
        }
        else
        {
            if (ch == '"' || ch == '\\')
                result += '\\';
            result += ch;
        }
    }
    result += '"';
    return result;
}

void write_range(std::ostream &out, Range range)
{
    out << "{\"minimum\":" << range.minimum << ",\"maximum\":" << range.maximum
        << ",\"min_inclusive\":" << range.min_inclusive << ",\"max_inclusive\":" << range.max_inclusive << "}";
}

void write_port(std::ostream &out, const PortDescriptor &p)
{
    out << "{\"id\":" << quote(p.id) << ",\"label\":" << quote(p.label)
        << ",\"direction\":" << quote(name(p.direction, directions)) << ",\"kind\":" << quote(name(p.kind, kinds))
        << ",\"required\":" << p.required << ",\"min_channels\":" << p.min_channels
        << ",\"max_channels\":" << p.max_channels << ",\"fan_in\":" << quote(name(p.fan_in, policies)) << "}";
}

void write_parameter(std::ostream &out, const ParameterDescriptor &p)
{
    out << "{\"id\":" << quote(p.id) << ",\"label\":" << quote(p.label) << ",\"description\":" << quote(p.description)
        << ",\"type\":" << quote(name(p.type, types)) << ",\"unit\":" << quote(name(p.unit, units))
        << ",\"default\":" << p.default_value << ",\"range\":";
    write_range(out, p.range);
    out << ",\"editor\":";
    write_range(out, p.editor);
    out << ",\"scale\":" << quote(name(p.scale, scales)) << ",\"update\":" << quote(name(p.update, rates))
        << ",\"smoothing\":" << quote(name(p.smoothing, smoothing)) << ",\"automatable\":" << p.automatable
        << ",\"modulatable\":" << p.modulatable << ",\"choices\":[";
    for (std::size_t i = 0; i < p.choices.size(); ++i)
        out << (i ? "," : "") << quote(p.choices[i]);
    out << "]}";
}

void describe(const NodeDescriptor &node)
{
    std::cout << node.id << " v" << node.version << "  " << node.label << '\n' << node.description << '\n';
    for (const auto &port : node.ports)
        std::cout << "  " << name(port.direction, directions) << " " << port.id << "  " << name(port.kind, kinds) << " "
                  << port.min_channels << "-" << port.max_channels << " channels\n";
    for (const auto &p : node.parameters)
        std::cout << "  " << p.id << " = " << p.default_value << " " << name(p.unit, units) << " "
                  << (p.range.min_inclusive ? "[" : "(") << p.range.minimum << ", " << p.range.maximum
                  << (p.range.max_inclusive ? "]" : ")") << "  " << name(p.scale, scales) << "  "
                  << name(p.update, rates) << "\n    " << p.description << '\n';
}
} // namespace

std::string catalog_json(std::span<const NodeDescriptor> nodes)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::boolalpha << std::setprecision(std::numeric_limits<double>::max_digits10);
    out << "{\"schema_version\":0,\"nodes\":[";
    for (std::size_t i = 0; i < nodes.size(); ++i)
    {
        const auto &node = nodes[i];
        out << (i ? "," : "") << "{\"id\":" << quote(node.id) << ",\"version\":" << node.version
            << ",\"label\":" << quote(node.label) << ",\"description\":" << quote(node.description)
            << ",\"has_settings_validator\":" << (node.validate_settings != nullptr) << ",\"ports\":[";
        for (std::size_t j = 0; j < node.ports.size(); ++j)
        {
            if (j)
                out << ',';
            write_port(out, node.ports[j]);
        }
        out << "],\"parameters\":[";
        for (std::size_t j = 0; j < node.parameters.size(); ++j)
        {
            if (j)
                out << ',';
            write_parameter(out, node.parameters[j]);
        }
        out << "]}";
    }
    out << "]}";
    return out.str();
}

Exit catalog(std::span<char *> args)
{
    const bool json = !args.empty() && args.back() == "--json"sv;
    if (json)
        args = args.first(args.size() - 1);
    auto registry = builtin_catalog();
    auto nodes = registry.nodes();
    if (args.size() == 2 && args.front() == "describe"sv)
    {
        const auto *node = registry.find(args.back());
        if (!node)
        {
            std::cerr << "sonus: unknown node ID\n";
            return Exit::configuration;
        }
        nodes = {node, 1};
    }
    else if (!args.empty())
    {
        std::cerr << "Usage: sonus catalog [describe ID] [--json]\n";
        return Exit::arguments;
    }
    if (json)
        std::cout << catalog_json(nodes) << '\n';
    else if (!args.empty())
        describe(nodes.front());
    else
        for (const auto &node : nodes)
            std::cout << node.id << " v" << node.version << "  " << node.label << '\n';
    return std::cout ? Exit::success : Exit::output;
}
} // namespace sonus::cli
