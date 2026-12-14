#pragma once
#include <memory>
#include <sonus/graph/validation.hpp>

namespace sonus {
class RenderPlan;
struct Compilation {
  GraphReport report;
  std::shared_ptr<const RenderPlan> plan;
};
// The immutable plan owns its settings. Neither input is retained.
[[nodiscard]] Compilation compile_graph(const Patch &patch, const Registry &registry,
                                        GraphOptions options = {});
} // namespace sonus
