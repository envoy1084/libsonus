#include "fixture.hpp"
#include "graph/arena.hpp"
#include <cmath>

namespace {
using namespace fixture;
using graph_detail::Arena;

// Independent serial oracle for the test diamond. The synthetic sum consumes
// two branches in patch order. No production mixer or file renderer is needed.
std::vector<Sample> render(const std::shared_ptr<const RenderPlan> &plan) {
  auto arena = Arena::create(plan, true);
  check(arena.has_value());
  std::vector<std::unique_ptr<Processor>> processors;
  for (const auto &op : plan->operations) {
    auto processor = op.execution.create(op.settings);
    check(processor && processor->prepare(plan->format) == Status::ok);
    processors.push_back(std::move(processor));
  }
  FrameIndex origin = 0;
  std::vector<Sample> result;
  for (const auto frames : {17U, 0U, 17U, 3U}) {
    for (std::size_t i = 0; i < processors.size(); ++i) {
      const auto &op = plan->operations[i];
      auto output = arena->block({i, frames}).value();
      if (op.type == "test.sum") {
        output.clear();
        for (const auto &link : op.inputs) {
          auto input = arena->block({link.slot, frames}).value().read();
          for (ChannelCount ch = 0; ch < output.channels(); ++ch) {
            auto dst = *output.channel(ch);
            auto src = *input.channel(ch);
            for (std::size_t j = 0; j < frames; ++j)
              dst[j] += src[j];
          }
        }
      } else if (op.inputs.empty()) {
        check(processors[i]->process({origin, output, {}, arena->scratch(i)}) ==
              Status::ok);
      } else {
        auto input = arena->block({op.inputs.front().slot, frames}).value().read();
        check(processors[i]->process(
                  {origin, output, std::span(&input, 1), arena->scratch(i)}) == Status::ok);
      }
      arena->retire(i);
    }
    auto signal = arena->block({plan->output_slot, frames}).value();
    check(std::ranges::equal(*signal.channel(0), *signal.channel(1)));
    const auto samples = *signal.channel(0);
    result.insert(result.end(), samples.begin(), samples.end());
    origin += frames;
  }
  return result;
}

void preserves_branches_and_partial_blocks() {
  auto patch = diamond();
  auto registry = catalog();
  for (int order = 0; order < 2; ++order) {
    auto unique =
        compile_graph(patch, registry, {.block_size = 17, .buffers = BufferMode::unique});
    auto reused = compile_graph(patch, registry, {.block_size = 17});
    check(unique.plan && reused.plan);
    auto reference = render(unique.plan);
    check(reference.size() == 37 && reference[1] == 0.375F && reference[35] == -0.375F);
    check(render(reused.plan) == reference);
    std::swap(patch.nodes[1].parameters, patch.nodes[2].parameters);
    std::swap(patch.connections[2], patch.connections[3]);
  }
  auto chain = diamond();
  chain.nodes.resize(3);
  chain.connections.resize(2);
  chain.connections[1].from.node.value = "left";
  chain.output.node.value = "right";
  auto unique =
      compile_graph(chain, registry, {.block_size = 17, .buffers = BufferMode::unique});
  auto reused = compile_graph(chain, registry, {.block_size = 17});
  check(unique.plan && reused.plan && unique.report.scratch_bytes == 768 &&
        reused.report.scratch_bytes == 256);
  auto result = render(reused.plan);
  check(result[1] == 0.0625F && result == render(unique.plan));
  // Restrict both gains to disjoint output. The second may recycle the
  // oscillator buffer only after the first has consumed it.
  auto separate = *registry.find("sonus.effect.gain");
  separate.id = "test.disjoint";
  separate.execution.processor.in_place = false;
  check(registry.add(separate).has_value());
  chain.nodes[1].type = separate.id;
  chain.nodes[2].type = separate.id;
  auto recycled = compile_graph(chain, registry, {.block_size = 17});
  check(recycled.plan && recycled.plan->memory.buffers == 2);
  check(render(recycled.plan) == result);
  auto debug = Arena::create(unique.plan, true);
  check(debug.has_value());
  auto source = debug->block({0, 17}).value();
  debug->retire(1);
  check(std::isnan((*source.channel(0))[0]));
}

void respects_pinned_outputs_and_alignment() {
  auto registry = catalog();
  auto tap = *registry.find("sonus.effect.gain");
  tap.id = "test.tap";
  tap.execution.required_side_effect = true;
  tap.execution.processor.scratch = {17, 1024};
  check(registry.add(tap).has_value());
  auto patch = diamond();
  patch.nodes.resize(2);
  patch.nodes[1].type = tap.id;
  patch.connections.resize(1);
  patch.output.node.value = "source";
  GraphOptions options{.block_size = 17, .limits = {.scratch_bytes = 1041}};
  auto exact = compile_graph(patch, registry, options);
  check(exact.plan && exact.plan->memory.buffers == 2 &&
        exact.report.scratch_bytes == 1041);
  auto arena = Arena::create(exact.plan);
  check(arena.has_value());
  auto original = arena->block({0, 17}).value();
  auto effect = arena->block({1, 17}).value();
  check(original.channel(0)->data() != effect.channel(0)->data());
  check(reinterpret_cast<std::uintptr_t>(original.channel(1)->data()) % 64 == 0);
  auto scratch = arena->scratch(1);
  check(scratch.size() == 17 &&
        reinterpret_cast<std::uintptr_t>(scratch.data()) % 1024 == 0);
  check(!arena->block({0, 18}) && !arena->block({2, 1}));
  --options.limits.scratch_bytes;
  auto rejected = compile_graph(patch, registry, options);
  check(!rejected.plan &&
        rejected.report.diagnostics.front().issue.code == PatchError::scratch_limit);
  tap.id = "test.overflow";
  tap.execution.processor.scratch.bytes = std::numeric_limits<std::size_t>::max() - 200;
  patch.nodes[1].type = tap.id;
  check(registry.add(tap).has_value());
  auto overflow = compile_graph(patch, registry, options);
  check(!overflow.plan &&
        overflow.report.diagnostics.front().issue.code == PatchError::size_overflow);
}
} // namespace
int main() try {
  preserves_branches_and_partial_blocks();
  respects_pinned_outputs_and_alignment();
} catch (const std::exception &error) {
  std::fprintf(stderr, "%s\n", error.what());
  return 1;
}
