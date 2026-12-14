#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <sonus/processing/processor.hpp>
#include <span>
#include <string>
#include <vector>

namespace sonus
{
enum class PortKind
{
    audio,
    control,
    event
};
enum class Direction
{
    input,
    output
};
enum class FanIn
{
    single,
    sum,
    merge
};
struct PortDescriptor
{
    std::string id;
    std::string label;
    Direction direction{};
    PortKind kind{PortKind::audio};
    bool required{true};
    ChannelCount min_channels{1};
    ChannelCount max_channels{sonus::max_channels};
    FanIn fan_in{FanIn::single};
};

enum class ParameterType
{
    real,
    integer,
    boolean,
    enumeration
};
enum class Unit
{
    unspecified,
    unitless,
    hertz,
    linear_gain
};
enum class Scale
{
    linear,
    logarithmic
};
enum class UpdateRate
{
    prepare,
    block,
    sample
};
enum class Smoothing
{
    none,
    linear,
    exponential
};

struct Range
{
    double minimum{};
    double maximum{};
    bool min_inclusive{true};
    bool max_inclusive{true};
    [[nodiscard]] bool contains(double value) const noexcept;
};

struct ParameterDescriptor
{
    std::string id;
    std::string label;
    std::string description;
    ParameterType type{};
    Unit unit{};
    double default_value{};
    Range range{};
    Range editor{};
    Scale scale{Scale::linear};
    std::vector<std::string> choices{};
    UpdateRate update{UpdateRate::prepare};
    Smoothing smoothing{Smoothing::none};
    bool automatable{};
    bool modulatable{};

    [[nodiscard]] bool accepts(double value) const noexcept;
    [[nodiscard]] std::optional<double> normalize(double value) const noexcept;
    [[nodiscard]] std::optional<double> denormalize(double position) const noexcept;
};

using SettingsValidator = Status (*)(RenderSpec, std::span<const double>) noexcept;
using ProcessorFactory = std::unique_ptr<Processor> (*)(std::span<const double>);
struct ExecutionInfo
{
    ProcessorInfo processor{};
    ProcessorFactory create{};
    std::size_t event_capacity{};
    bool required_side_effect{};
};
struct NodeDescriptor
{
    std::string id;
    std::uint32_t version{};
    std::string label;
    std::string description;
    std::vector<PortDescriptor> ports;
    std::vector<ParameterDescriptor> parameters;
    SettingsValidator validate_settings{};
    ExecutionInfo execution{};
    // Values follow descriptor order. Call after descriptor registration.
    [[nodiscard]] Status check_settings(RenderSpec render, std::span<const double> values) const noexcept;
};
} // namespace sonus
