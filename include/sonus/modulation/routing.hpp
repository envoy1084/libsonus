#pragma once
#include <optional>
#include <sonus/core/types.hpp>
#include <string>
namespace sonus
{
struct Macro
{
    std::string id;
    std::string label{};
    std::string description{};
    std::string unit{};
    double minimum{}, maximum{1}, default_value{};
    std::optional<double> value{};
    bool operator==(const Macro &) const = default;
};
enum class SourceKind
{
    constant,
    sine,
    triangle,
    sample_hold
};
struct ControlSource
{
    std::string id;
    SourceKind kind{};
    double value{};
    double rate{1};
    double phase{};
    FrameCount period{1};
    bool operator==(const ControlSource &) const = default;
};
enum class Combine
{
    replace,
    add,
    multiply
};
enum class Mapping
{
    linear,
    logarithmic
};
enum class Polarity
{
    unipolar,
    bipolar
};
enum class RangePolicy
{
    reject,
    clamp
};
struct ModulationRoute
{
    std::string id, source, target;
    Combine mode{Combine::add};
    Mapping mapping{};
    double minimum{}, maximum{1};
    double depth{1}, offset{};
    Polarity polarity{};
    RangePolicy policy{};
    bool operator==(const ModulationRoute &) const = default;
};
} // namespace sonus
