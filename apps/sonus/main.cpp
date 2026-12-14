#include "catalog.hpp"
#include "exit.hpp"
#include "graph.hpp"
#include "offline.hpp"
#include "tone.hpp"

#include <exception>
#include <sonus/version.hpp>

#include <csignal>
#include <cstdio>
#include <iostream>
#include <span>
#include <string_view>

namespace
{
using sonus::cli::Exit;

constexpr std::string_view usage = R"(Usage: sonus tone --out FILE [options]
  --frequency HZ   Positive, below half the rate (440)
  --rate HZ        Sample rate (48000)
  --frames COUNT   Exact length instead of --duration
  --duration SEC   Length in seconds (1)
  --gain PEAK      Linear amplitude between 0 and 1 (0.1)
  --channels N     Mono or stereo (2)
  --block-size N   Frames per processing block (512)
  --out FILE       New PCM16 WAV file, never overwritten
  --help           Show help
  --version        Show version
Usage: sonus render FILE --out FILE [--duration SEC | --frames N] [--block-size N]
  [--macro ID=VALUE] [--start-frame N] [--loop-start N --loop-end N]
  [--max-scratch BYTES] [--unique] [--strict] [--json]
Usage: sonus inspect FILE [--controls] [--frame N] [--macro ID=VALUE] [--plan] [--memory] [--unique] [--json] [--block-size N]
Usage: sonus validate FILE [--json] [--strict] [--block-size N] [--max-scratch BYTES]
Usage: sonus catalog [describe ID] [--json]
)";

Exit run(std::span<char *> args)
{
    if (!args.empty() && std::string_view(args.front()) == "inspect")
        return sonus::cli::graph(args.subspan(1), true);
    if (!args.empty() && std::string_view(args.front()) == "validate")
        return sonus::cli::graph(args.subspan(1));
    if (!args.empty() && std::string_view(args.front()) == "catalog")
        return sonus::cli::catalog(args.subspan(1));
    if (!args.empty() && std::string_view(args.front()) == "render")
    {
        if (args.size() == 2 && std::string_view(args[1]) == "--help")
        {
            std::cout << usage;
            return Exit::success;
        }
        std::signal(SIGINT, sonus::cli::cancel_render);
        std::signal(SIGTERM, sonus::cli::cancel_render);
        return sonus::cli::render(args.subspan(1));
    }
    const bool tone = !args.empty() && std::string_view(args.front()) == "tone";
    if (tone)
        args = args.subspan(1);
    if (args.size() == 1)
    {
        const std::string_view flag = args.front();
        if (flag == "--help")
        {
            std::cout << usage;
            return Exit::success;
        }
        if (flag == "--version")
        {
            std::cout << "libsonus " << sonus::version() << '\n';
            return Exit::success;
        }
    }

    if (!tone)
    {
        std::cerr << usage;
        return Exit::arguments;
    }
    const auto options = sonus::cli::parse_tone(args);
    if (!options)
    {
        std::cerr << "sonus: " << options.error() << "\nTry sonus tone --help\n";
        return Exit::arguments;
    }
    std::signal(SIGINT, sonus::cli::cancel_render);
    std::signal(SIGTERM, sonus::cli::cancel_render);
    return sonus::cli::render_tone(*options);
}
} // namespace

int main(int argc, char **argv)
try
{
    if (argc < 2)
    {
        std::cerr << usage;
        return static_cast<int>(Exit::arguments);
    }
    return static_cast<int>(run(std::span(argv, static_cast<std::size_t>(argc)).subspan(1)));
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "sonus: %s\n", error.what());
    return static_cast<int>(Exit::internal);
}
