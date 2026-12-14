#include <sonus/audio/audio_block.hpp>
#include <sonus/core/status.hpp>
#include <sonus/core/types.hpp>

namespace sonus
{
Status validate_io(ReadBlock input, AudioBlock output) noexcept
{
    if (input.channels() == 0 || input.channels() != output.channels())
        return Status::invalid_channel_count;
    if (input.frames() != output.frames())
        return Status::channel_size_mismatch;

    bool identical = true;
    bool overlaps = false;
    for (ChannelCount i = 0; i < input.channels(); ++i)
    {
        const auto source = *input.channel(i);
        identical &= source.data() == output.channel(i)->data();
        for (ChannelCount j = 0; j < output.channels(); ++j)
            overlaps |= detail::overlaps(source, *output.channel(j));
    }
    return overlaps && !identical ? Status::overlapping_samples : Status::ok;
}
} // namespace sonus
