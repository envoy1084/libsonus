#pragma once
#include <nlohmann/json.hpp>
#include <sonus/graph/compiler.hpp>
namespace sonus::cli {
[[nodiscard]] nlohmann::json describe_plan(const RenderPlan &plan);
void print_plan(const RenderPlan &plan);
} // namespace sonus::cli
