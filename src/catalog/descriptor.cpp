#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <span>

namespace sonus
{
bool Range::contains(double value) const noexcept
{
    return std::isfinite(value) && (min_inclusive ? value >= minimum : value > minimum) &&
           (max_inclusive ? value <= maximum : value < maximum);
}

bool ParameterDescriptor::accepts(double value) const noexcept
{
    return range.contains(value) && (type == ParameterType::real || std::trunc(value) == value);
}

std::optional<double> ParameterDescriptor::normalize(double value) const noexcept
{
    if (!accepts(value) || !editor.contains(value))
        return {};
    double low = editor.minimum;
    double high = editor.maximum;
    if (scale == Scale::logarithmic)
    {
        low = std::log(low);
        high = std::log(high);
        value = std::log(value);
    }
    if (!(high > low))
        return {};
    return (value - low) / (high - low);
}

std::optional<double> ParameterDescriptor::denormalize(double position) const noexcept
{
    if (!(position >= 0 && position <= 1) || !(editor.minimum < editor.maximum))
        return {};
    double value = std::lerp(editor.minimum, editor.maximum, position);
    if (scale == Scale::logarithmic && position != 0 && position != 1)
        value = std::clamp(std::exp(std::lerp(std::log(editor.minimum), std::log(editor.maximum), position)),
                           editor.minimum, editor.maximum);
    if (type != ParameterType::real)
        value = std::round(value);
    if (!accepts(value))
        return {};
    return value;
}

Status NodeDescriptor::check_settings(RenderSpec render, std::span<const double> values) const noexcept
{
    if (auto status = validate(render); status != Status::ok)
        return status;
    if (values.size() != parameters.size())
        return Status::invalid_parameter;
    for (std::size_t i = 0; i < values.size(); ++i)
        if (!parameters[i].accepts(values[i]))
            return Status::invalid_parameter;
    return validate_settings ? validate_settings(render, values) : Status::ok;
}
} // namespace sonus
