#include "inspect.hpp"
#include "graph/render_plan.hpp"
#include <iostream>

namespace sonus::cli {
nlohmann::json describe_plan(const RenderPlan &plan) {
  using Json = nlohmann::json;
  Json steps = Json::array();
  for (const auto &op : plan.operations) {
    Json inputs = Json::array();
    for (const auto &in : op.inputs)
      inputs.push_back({{"slot", in.slot},
                        {"source_port", in.source_port},
                        {"target_port", in.target_port}});
    steps.push_back({{"slot", steps.size()},
                     {"node", op.id},
                     {"type", op.type},
                     {"version", op.revision},
                     {"settings", op.settings},
                     {"inputs", std::move(inputs)}});
  }
  return {{"block_size", plan.format.max_block_size},
          {"steps", std::move(steps)},
          {"output_slot", plan.output_slot},
          {"output_port", plan.output_port}};
}
void print_plan(const RenderPlan &plan) {
  std::cout << "Block capacity " << plan.format.max_block_size << " frames\n";
  for (std::size_t i = 0; i < plan.operations.size(); ++i) {
    const auto &op = plan.operations[i];
    std::cout << i << "  " << op.id << "  " << op.type;
    for (const auto &in : op.inputs)
      std::cout << "  input " << in.target_port << " <- slot " << in.slot << " port "
                << in.source_port;
    std::cout << '\n';
  }
  std::cout << "Output slot " << plan.output_slot << " port " << plan.output_port << '\n';
}
} // namespace sonus::cli
