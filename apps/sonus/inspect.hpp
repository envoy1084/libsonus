#pragma once
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <sonus/graph/compiler.hpp>
#include <sonus/graph/validation.hpp>
namespace sonus::cli
{
[[nodiscard]] std::optional<nlohmann::json> describe_controls(const std::shared_ptr<const RenderPlan> &plan);
[[nodiscard]] nlohmann::json describe_graph(const GraphReport &report, bool accepted);
[[nodiscard]] nlohmann::json describe_plan(const RenderPlan &plan);
[[nodiscard]] nlohmann::json describe_memory(const RenderPlan &plan);
void print_memory(const RenderPlan &plan);
void print_plan(const RenderPlan &plan);
} // namespace sonus::cli
