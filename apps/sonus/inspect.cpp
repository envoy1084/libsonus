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
                     {"buffer", plan.memory.values[steps.size()].buffer},
                     {"node", op.id},
                     {"type", op.type},
                     {"version", op.revision},
                     {"settings", op.settings},
                     {"inputs", std::move(inputs)}});
  }
  Json events = Json::array();
  for (const auto &event : plan.events)
    events.push_back({{"frame", std::to_string(event.frame)},
                      {"slot", event.slot},
                      {"parameter", event.parameter},
                      {"value", event.value}});
  return {{"block_size", plan.format.max_block_size},
          {"events", std::move(events)},

          {"steps", std::move(steps)},
          {"output_slot", plan.output_slot},
          {"output_port", plan.output_port}};
}
void print_plan(const RenderPlan &plan) {
  for (const auto &event : plan.events)
    std::cout << "Frame " << event.frame << ", " << plan.operations[event.slot].id
              << " parameter " << event.parameter << " = " << event.value << '\n';
  std::cout << "Block capacity " << plan.format.max_block_size << " frames\n";
  for (std::size_t i = 0; i < plan.operations.size(); ++i) {
    const auto &op = plan.operations[i];
    std::cout << i << "  " << op.id << "  " << op.type << "  buffer "
              << plan.memory.values[i].buffer;
    for (const auto &in : op.inputs)
      std::cout << "  input " << in.target_port << " <- slot " << in.slot << " port "
                << in.source_port;
    std::cout << '\n';
  }
  std::cout << "Output slot " << plan.output_slot << " port " << plan.output_port << '\n';
}
} // namespace sonus::cli

namespace sonus::cli {
nlohmann::json describe_memory(const RenderPlan &plan) {
  const auto &memory = plan.memory;
  auto values = nlohmann::json::array();
  for (const auto &value : memory.values) {
    values.push_back({{"slot", values.size()},
                      {"buffer", value.buffer},
                      {"offset", value.buffer * memory.buffer_bytes},
                      {"last_read", value.last_read},
                      {"pinned", value.last_read == memory.values.size()}});
  }
  return {{"block_size", plan.format.max_block_size},
          {"alignment", memory.alignment},
          {"logical_buffers", memory.values.size()},
          {"physical_buffers", memory.buffers},
          {"plane_bytes", memory.plane_bytes},
          {"buffer_bytes", memory.buffer_bytes},
          {"audio_bytes", memory.buffer_bytes * memory.buffers},
          {"scratch_offset", memory.scratch_offset},
          {"control_bytes", memory.control_bytes},
          {"control_state_bytes", plan.targets.size() * sizeof(graph_detail::ControlState)},
          {"processor_scratch_bytes", memory.scratch_bytes},
          {"total_bytes", memory.total_bytes},
          {"unique_bytes", memory.unique_bytes},
          {"saved_bytes", memory.unique_bytes - memory.total_bytes},
          {"values", std::move(values)}};
}
void print_memory(const RenderPlan &plan) {
  const auto &m = plan.memory;
  std::cout << "Working memory for " << plan.format.max_block_size << " frames, "
            << m.alignment << "-byte alignment\n"
            << "Buffers  " << m.values.size() << " logical, " << m.buffers << " physical\n"
            << "Audio  " << m.buffers * m.buffer_bytes << " bytes, processor scratch  "
            << m.scratch_bytes << " bytes, controls " << m.control_bytes << " bytes\n"
            << "Total  " << m.total_bytes << " bytes, unique  " << m.unique_bytes
            << " bytes, saved  " << m.unique_bytes - m.total_bytes << " bytes\n";
  for (std::size_t i = 0; i < m.values.size(); ++i) {
    const auto &value = m.values[i];
    std::cout << "  " << plan.operations[i].id << "  offset "
              << value.buffer * m.buffer_bytes;
    if (value.last_read == m.values.size())
      std::cout << "  pinned output\n";
    else
      std::cout << "  last read at slot " << value.last_read << '\n';
  }
}
} // namespace sonus::cli
