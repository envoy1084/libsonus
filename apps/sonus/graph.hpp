#pragma once
#include "exit.hpp"
#include "offline.hpp"
#include <sonus/graph/validation.hpp>
#include <span>
namespace sonus::cli
{
struct GraphRequest
{
    GraphOptions options{};
    bool json{};
    bool strict{};
    bool plan{};
    bool memory{};
    bool controls{};
};
[[nodiscard]] bool parse_graph(GraphRequest &request, std::span<char *> args, OutputOptions *output = nullptr);
[[nodiscard]] Exit graph(std::span<char *> args, bool inspect = false);
[[nodiscard]] Exit render(std::span<char *> args);
} // namespace sonus::cli
