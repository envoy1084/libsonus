#include "graph.hpp"
#include "inspect.hpp"
#include <charconv>
#include <iostream>
#include <nlohmann/json.hpp>
#include <set>
#include <sonus/graph/validation.hpp>

namespace sonus::cli {
namespace {
using Json = nlohmann::json;
template <typename T> bool number(std::string_view text, T &value) {
  const auto *begin = text.data();
  auto end = begin + text.size();
  auto result = std::from_chars(begin, end, value);
  return result.ec == std::errc{} && result.ptr == end;
}
} // namespace
bool parse_graph(GraphRequest &request, std::span<char *> args, OutputOptions *output) {
  std::set<std::string_view> seen;
  while (!args.empty()) {
    std::string_view flag = args.front();
    args = args.subspan(1);
    if (!seen.insert(flag).second)
      return false;
    if (flag == "--memory")
      request.memory = true;
    else if (flag == "--unique")
      request.options.buffers = BufferMode::unique;
    else if (flag == "--plan")
      request.plan = true;
    else if (flag == "--json")
      request.json = true;
    else if (flag == "--strict")
      request.strict = true;
    else {
      if (args.empty() || !*args.front() ||
          std::string_view(args.front()).starts_with("--"))
        return false;
      if (flag == "--block-size") {
        if (!number(args.front(), request.options.block_size))
          return false;
      } else if (flag == "--max-scratch") {
        if (!number(args.front(), request.options.limits.scratch_bytes))
          return false;
      } else if (output && flag == "--start-frame") {
        if (!number(args.front(), output->start.emplace()))
          return false;
      } else if (output && (flag == "--loop-start" || flag == "--loop-end")) {
        if (!output->loop)
          output->loop.emplace();
        auto &region = *output->loop;
        if (!number(args.front(), flag == "--loop-start" ? region.start : region.end))
          return false;
      } else if (output && flag == "--frames") {
        if (!number(args.front(), output->frames.emplace()))
          return false;
      } else if (output && flag == "--duration") {
        if (!number(args.front(), output->duration))
          return false;
      } else if (output && flag == "--out") {
        output->destination = args.front();
      } else
        return false;
      args = args.subspan(1);
    }
  }
  return !output || (seen.contains("--loop-start") == seen.contains("--loop-end") &&
                     !request.plan && !request.memory && !output->destination.empty() &&
                     !(output->frames && seen.contains("--duration")));
}
Json describe_graph(const GraphReport &report, bool accepted) {
  Json diagnostics = Json::array();
  for (const auto &d : report.diagnostics) {
    Json item = {{"code", diagnostic_code(d.issue.code)},
                 {"severity", d.severity == Severity::error ? "error" : "warning"},
                 {"path", d.issue.path},
                 {"message", d.issue.message},
                 {"suggestion", d.suggestion}};
    if (!d.endpoint.empty())
      item["endpoint"] = d.endpoint;
    if (!d.related_path.empty())
      item["related_path"] = d.related_path;
    if (!d.cycle.empty())
      item["cycle"] = d.cycle;
    diagnostics.push_back(std::move(item));
  }
  return {{"valid", report.valid()},         {"accepted", accepted},
          {"errors", report.errors},         {"warnings", report.warnings},
          {"operations", report.operations}, {"event_slots", report.events},
          {"truncated", report.truncated()}, {"diagnostics", std::move(diagnostics)}};
}
Exit graph(std::span<char *> args, bool inspect) {
  GraphRequest request;
  if (args.empty() || std::string_view(args.front()).starts_with("--") ||
      !parse_graph(request, args.subspan(1)) ||
      inspect != (request.plan || request.memory)) {
    std::cerr << "Usage: sonus inspect FILE [--plan] [--memory] [--unique] | sonus "
                 "validate FILE [--strict] "
                 "[--json] [--block-size N] "
                 "[--max-scratch BYTES]\n";
    return Exit::arguments;
  }
  auto catalog = builtin_catalog();
  auto loaded = load_patch(args.front(), catalog);
  Compilation compiled;
  auto &report = compiled.report;
  if (!loaded) {
    report.errors = 1;
    report.diagnostics.push_back(
        {loaded.error(), "Correct the patch at the reported path."});
  } else
    compiled = compile_graph(loaded->patch, catalog, request.options);
  const bool accepted = report.valid() && (!request.strict || !report.warnings);
  auto result = describe_graph(report, accepted);
  if (loaded) {
    const auto &patch = loaded->patch;
    result["sample_rate"] = patch.sample_rate;
    result["channels"] = patch.channels;
    result["scheduled_events"] = patch.events.size();
    result["nodes"] = patch.nodes.size();
    result["connections"] = patch.connections.size();
    result["output"] = patch.output.node.value + "." + patch.output.port;
  }
  if (request.plan && compiled.plan)
    result["plan"] = describe_plan(*compiled.plan);
  if ((request.memory || request.plan) && compiled.plan)
    result["memory"] = describe_memory(*compiled.plan);
  if (loaded)
    result["scratch_bytes"] = report.scratch_bytes;
  if (request.json)
    std::cout << result.dump() << '\n';
  else {
    std::cout << (accepted ? "Patch valid" : "Patch rejected") << "  " << report.errors
              << " errors, " << report.warnings << " warnings\n";
    if (loaded)
      std::cout << loaded->patch.sample_rate << " Hz, " << loaded->patch.channels
                << (loaded->patch.channels == 1 ? " channel, " : " channels, ")
                << loaded->patch.nodes.size()
                << (loaded->patch.nodes.size() == 1 ? " node, " : " nodes, ")
                << loaded->patch.connections.size()
                << (loaded->patch.connections.size() == 1 ? " connection, output "
                                                          : " connections, output ")
                << result["output"].get<std::string>() << '\n';
    for (const auto &d : report.diagnostics) {
      std::cout << diagnostic_code(d.issue.code) << " " << d.issue.path << " " << d.endpoint
                << " " << d.issue.message << ". " << d.suggestion << '\n';
      for (const auto &edge : d.cycle)
        std::cout << "  " << edge << '\n';
    }
    if (request.plan && compiled.plan)
      print_plan(*compiled.plan);
    if (request.memory && compiled.plan)
      print_memory(*compiled.plan);
    if (report.truncated())
      std::cout << "Additional diagnostics omitted\n";
  }
  if (!std::cout)
    return Exit::output;
  if (!loaded && loaded.error().code == PatchError::io)
    return Exit::output;
  return accepted ? Exit::success : Exit::configuration;
}
} // namespace sonus::cli
