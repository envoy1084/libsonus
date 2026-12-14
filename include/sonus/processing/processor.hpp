#pragma once
#include <cstddef>
#include <optional>
#include <sonus/audio/audio_block.hpp>
#include <sonus/core/render_spec.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>
#include <span>

namespace sonus
{
enum class TailKind
{
    none,
    finite,
    infinite,
    unknown
};
struct Tail
{
    TailKind kind{TailKind::none};
    FrameIndex frames{};
};
struct ScratchRequirement
{
    std::size_t bytes{};
    std::size_t alignment{1};
};

struct ProcessorInfo
{
    bool has_input{};
    bool in_place{};
    FrameIndex latency{};
    Tail tail{};
    ScratchRequirement scratch{};
};

// One output port. Its active span determines the frame count for every port.
struct ParameterBlock
{
    std::size_t index;
    std::span<const double> values;
};
struct ProcessContext
{
    FrameIndex origin;
    AudioBlock output;
    std::span<const ReadBlock> inputs{};
    std::span<std::byte> scratch{};
    std::span<const ParameterBlock> parameters{};
};

struct ParameterUpdate
{
    std::size_t index;
    double value;
};
class Processor
{
  public:
    virtual ~Processor() = default;
    Processor(const Processor &) = delete;
    Processor &operator=(const Processor &) = delete;
    [[nodiscard]] ProcessorInfo info() const noexcept
    {
        return info_;
    }
    [[nodiscard]] bool prepared() const noexcept
    {
        return render_.has_value();
    }
    [[nodiscard]] Status prepare(RenderSpec render) noexcept;
    void reset() noexcept;
    [[nodiscard]] Status set_parameter(ParameterUpdate parameter) noexcept
    {
        return prepared() ? update(parameter) : Status::unprepared;
    }
    // Failure silences the entire supplied output, including any aliased input.
    [[nodiscard]] Status process(ProcessContext context) noexcept;

  protected:
    explicit Processor(ProcessorInfo info) noexcept : info_(info)
    {
    }

  private:
    [[nodiscard]] Status validate_context(const ProcessContext &context) const noexcept;
    virtual Status update(ParameterUpdate) noexcept
    {
        return Status::invalid_parameter;
    }
    virtual Status configure(RenderSpec render) noexcept = 0;
    virtual void restart() noexcept = 0;
    virtual Status render_block(ProcessContext context) noexcept = 0;
    ProcessorInfo info_;
    std::optional<RenderSpec> render_;
};
} // namespace sonus
