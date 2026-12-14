#include "render_plan.hpp"
#include "resolve.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <sonus/audio/prepared_buffer.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/types.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <vector>

namespace sonus::graph_detail
{
namespace
{
void assign(RenderPlan &plan, bool reuse)
{
    auto &memory = plan.memory;
    auto &values = memory.values;
    const auto count = plan.operations.size();
    values.resize(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        values[i].last_read = i;
        for (const auto &link : plan.operations[i].inputs)
            values[link.slot].last_read = i;
    }
    // The host still needs this signal after the final operation.
    values[plan.output_slot].last_read = count;
    std::vector<std::vector<std::size_t>> ending(count);
    for (std::size_t i = 0; i < count; ++i)
        if (values[i].last_read < count)
            ending[values[i].last_read].push_back(i);
    std::vector<std::size_t> available;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto &operation = plan.operations[i];
        auto &value = values[i];
        const auto input = operation.inputs.size() == 1 ? operation.inputs.front().slot : count;
        const bool overwrite =
            reuse && operation.execution.processor.in_place && input < count && values[input].last_read == i;
        if (overwrite)
            value.buffer = values[input].buffer;
        else if (reuse && !available.empty())
        {
            value.buffer = available.back();
            available.pop_back();
        }
        else
            value.buffer = memory.buffers++;
        for (auto slot : ending[i])
        {
            if (overwrite && slot == input)
                continue;
            value.retired.push_back(values[slot].buffer);
            available.push_back(values[slot].buffer);
        }
    }
}

std::size_t assign_controls(RenderPlan &plan, bool reuse)
{
    if (!reuse || plan.targets.size() < 3)
    {
        for (std::size_t i = 0; i < plan.targets.size(); ++i)
            plan.targets[i].buffer = i;
        return plan.targets.size();
    }

    // Node parameters stay live through the audio pass. Other signals can
    // return their storage as soon as their final route has read it.
    std::vector<std::size_t> reads(plan.targets.size());
    for (const auto &target : plan.targets)
        for (const auto &edge : target.routes)
            ++reads[edge.source];
    std::vector<std::size_t> free;
    std::size_t count = 0;
    for (auto slot : plan.control_order)
    {
        auto &target = plan.targets[slot];
        if (free.empty())
            target.buffer = count++;
        else
        {
            target.buffer = free.back();
            free.pop_back();
        }
        for (const auto &edge : target.routes)
        {
            const auto &source = plan.targets[edge.source];
            if (--reads[edge.source] == 0 && source.slot == SIZE_MAX)
                free.push_back(source.buffer);
        }
        if (!reads[slot] && target.slot == SIZE_MAX)
            free.push_back(target.buffer);
    }
    return count;
}

bool aligned_total(std::size_t count, const MemoryLayout &memory, std::size_t controls, std::size_t &total)
{
    constexpr auto max = std::numeric_limits<std::size_t>::max();
    if (count > max / memory.buffer_bytes)
        return false;
    const auto audio = count * memory.buffer_bytes;
    if (controls > max - audio)
        return false;
    const auto pad = (memory.alignment - (audio + controls) % memory.alignment) % memory.alignment;
    if (audio > max - pad || memory.scratch_bytes > max - (audio + pad))
        return false;
    total = audio + pad + memory.scratch_bytes;
    if (controls > max - total)
        return false;
    total += controls;
    return true;
}
} // namespace

void layout(Graph &graph, RenderPlan &plan)
{
    auto &memory = plan.memory;
    constexpr auto alignment = PreparedBuffer::alignment;
    static_assert(max_block_frames <=
                  (std::numeric_limits<std::size_t>::max() / max_channels - alignment) / sizeof(Sample));
    const auto bytes = sizeof(Sample) * plan.format.max_block_size;
    memory.plane_bytes = (bytes + alignment - 1) / alignment * alignment;
    memory.buffer_bytes = memory.plane_bytes * plan.format.channels;
    memory.alignment = alignment;
    for (const auto &op : plan.operations)
    {
        const auto request = op.execution.processor.scratch;
        if (!request.bytes)
            continue;
        memory.alignment = std::max(memory.alignment, request.alignment);
        memory.scratch_bytes = std::max(memory.scratch_bytes, request.bytes);
    }
    if (memory.alignment > 4096)
    {
        graph.error(PatchError::unsupported_layout, "/nodes", "Unsupported arena alignment",
                    "Request at most 4096-byte alignment.");
        return;
    }
    const auto control_size = sizeof(double) * plan.format.max_block_size;
    if (plan.targets.size() > SIZE_MAX / control_size)
    {
        graph.error(PatchError::size_overflow, "/automation", "Control storage overflow", "Reduce block capacity.");
        return;
    }
    const bool reuse = graph.options.buffers == BufferMode::reuse;
    memory.control_bytes = control_size * assign_controls(plan, reuse);
    assign(plan, reuse);
    if (!aligned_total(memory.buffers, memory, memory.control_bytes, memory.total_bytes) ||
        !aligned_total(memory.values.size(), memory, control_size * plan.targets.size(), memory.unique_bytes))
    {
        graph.error(PatchError::size_overflow, "/nodes", "Aligned storage size overflow",
                    "Reduce block capacity or processor requirements.");
        return;
    }
    memory.scratch_offset = memory.total_bytes - memory.scratch_bytes;
    graph.report.scratch_bytes = memory.total_bytes;
    if (memory.total_bytes > graph.options.limits.scratch_bytes)
        graph.error(PatchError::scratch_limit, "/nodes", "Scratch budget exceeded",
                    "Provide at least " + std::to_string(memory.total_bytes) + " bytes or reduce the block size.");
}
} // namespace sonus::graph_detail
