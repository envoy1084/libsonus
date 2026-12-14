#pragma once
#include <cstddef>
#include <map>
#include <sonus/automation/lane.hpp>
#include <sonus/automation/smoothing.hpp>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/core/types.hpp>
#include <sonus/modulation/routing.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/random/stream.hpp>
#include <span>
#include <string>
#include <vector>
namespace sonus::graph_detail
{
struct Segment
{
    AutomationPoint point;
    double log_start{}, log_end{};
};
using TargetIndex = std::map<std::string, std::size_t>;
struct Route
{
    ModulationRoute spec;
    std::size_t source;
    double log_start{}, log_end{};
    [[nodiscard]] double map(double normalized) const noexcept;
};
struct Target
{
    std::size_t slot;
    std::size_t parameter;
    double initial;
    std::string name;
    Range range;
    std::string lane{};
    std::vector<Segment> segments{};
    bool modulatable{true};
    bool clamp{};
    SourceKind kind{SourceKind::constant};
    double phase{};
    FrameCount period{1};
    RandomKey random{};
    std::vector<Route> routes{};
    bool has_events{};
    std::size_t buffer{};
};
struct ControlState
{
    std::size_t cursor{};
    Smoother base;
    double phase{};
    void apply_lane(FrameIndex frame, const Target &target, std::span<double> values) noexcept;
};
struct Graph;
} // namespace sonus::graph_detail
namespace sonus
{
class RenderPlan;
namespace graph_detail
{
void register_sources(Graph &, RenderPlan &, TargetIndex &);
void route_controls(Graph &, RenderPlan &, const TargetIndex &);
void compile_controls(Graph &graph, RenderPlan &plan, std::span<const std::size_t> slots);
} // namespace graph_detail
} // namespace sonus
