#pragma once
#include <sonus/core/types.hpp>
#include <string>
#include <vector>

namespace sonus
{
enum class Curve
{
    step,
    linear,
    exponential
};
struct AutomationPoint
{
    FrameIndex frame{};
    double value{};
    Curve curve{Curve::step};
    bool operator==(const AutomationPoint &) const = default;
};
struct AutomationLane
{
    std::string id;
    std::string node;
    std::string parameter;
    std::vector<AutomationPoint> points;
    bool operator==(const AutomationLane &) const = default;
};
} // namespace sonus
