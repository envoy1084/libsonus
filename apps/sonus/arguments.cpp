#include "tone.hpp"

#include <charconv>
#include <expected>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

namespace sonus::cli
{
namespace
{
template <typename T> bool parse_number(std::string_view text, T &number)
{
    const auto *begin = text.data();
    const auto *end = begin + text.size();
    const auto [ptr, error] = std::from_chars(begin, end, number);
    return error == std::errc{} && ptr == end;
}
} // namespace

std::expected<ToneOptions, std::string> parse_tone(std::span<char *> args)
{
    ToneOptions options;
    std::set<std::string_view> seen;
    while (!args.empty())
    {
        const std::string_view key = args.front();
        if (!seen.insert(key).second)
            return std::unexpected("duplicate option " + std::string(key));
        if (args.size() < 2 || std::string_view(args[1]).starts_with("--") || !*args[1])
            return std::unexpected("missing value for " + std::string(key));

        const std::string_view value = args[1];
        args = args.subspan(2);
        bool valid = true;
        if (key == "--frequency")
            valid = parse_number(value, options.tone.frequency);
        else if (key == "--gain")
            valid = parse_number(value, options.tone.amplitude);
        else if (key == "--rate")
            valid = parse_number(value, options.render.sample_rate);
        else if (key == "--channels")
            valid = parse_number(value, options.render.channels);
        else if (key == "--block-size")
            valid = parse_number(value, options.render.max_block_size);
        else if (key == "--frames")
            valid = parse_number(value, options.output.frames.emplace());
        else if (key == "--duration")
            valid = parse_number(value, options.output.duration);
        else if (key == "--out")
            options.output.destination = value;
        else
            return std::unexpected("unknown option " + std::string(key));
        if (!valid)
            return std::unexpected("invalid number for " + std::string(key));
    }
    if (options.output.destination.empty())
        return std::unexpected("--out requires a destination");
    if (options.output.frames && seen.contains("--duration"))
        return std::unexpected("choose either --frames or --duration");
    return options;
}
} // namespace sonus::cli
