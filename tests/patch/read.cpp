#include "check.hpp"
#include <cstdint>
#include <cstdio>
#include <exception>
#include <initializer_list>
#include <limits>
#include <sonus/catalog/registry.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <string_view>

namespace
{
using namespace sonus;
constexpr std::string_view source =
    R"({"version":0,"seed":"0","sample_rate":48000,"channels":2,"nodes":[{"id":"a","type":"sonus.oscillator.sine","version":0}],"connections":[],"output":"a.out"})";

void bounded_input(const Registry &catalog)
{
    PatchLimits limits{source.size(), 3, 21, 12, 1, 0};
    auto loaded = read_patch(source, catalog, limits);
    check(loaded && loaded->nodes.front().parameters.empty());
    for (auto policy : {&PatchLimits::bytes, &PatchLimits::depth, &PatchLimits::string_bytes, &PatchLimits::values,
                        &PatchLimits::nodes})
    {
        auto smaller = limits;
        --(smaller.*policy);
        auto result = read_patch(source, catalog, smaller);
        check(!result && result.error().code == PatchError::limit);
    }
    auto oversized = load_patch("examples/tone.sonus.json", catalog, {.bytes = 30});
    check(!oversized && oversized.error().code == PatchError::limit);
    auto no_connections = load_patch("examples/tone.sonus.json", catalog, {.connections = 0});
    check(!no_connections && no_connections.error().path == "/connections/0");
}

void rejects_bad_documents(const Registry &catalog)
{
    struct BadInput
    {
        std::string input;
        PatchError code;
        std::string path;
    };
    for (const auto &example : std::initializer_list<BadInput>{
             {R"({"nodes":[{"parameters":{"gain":0,"g\u0061in":1}}]})", PatchError::duplicate_key,
              "/nodes/0/parameters/gain"},
             {"{\"x\":\"\xff\"}", PatchError::syntax, "/x"},
             {R"({"x":1e999})", PatchError::invalid_number, "/x"},
             {R"({"x":1e-999})", PatchError::invalid_number, "/x"},
             {R"({"version":1})", PatchError::unsupported_version, "/version"},
             {R"({"version":4})", PatchError::unsupported_version, "/version"},
             {std::string(source) + std::string(1, '\0'), PatchError::syntax, ""},
             {R"({"version":0,"x\n~/":true})", PatchError::invalid_field, "/x?~0~1"},
         })
    {
        auto result = read_patch(example.input, catalog);
        check(!result && result.error().code == example.code && result.error().path == example.path);
    }
    auto hostile = read_patch("{\"version\":0,\"" + std::string(1024, 'a') + "\":0}", catalog);
    check(!hostile && hostile.error().path.size() <= 192);
    check(read_patch(source, catalog).has_value());
}

void resolves_authored_settings(const Registry &catalog)
{
    auto result = load_patch("examples/tone.sonus.json", catalog);
    check(result && result->seed == std::numeric_limits<std::uint64_t>::max());
    check(result->nodes[0].parameters.at("frequency") == 440);
    check(result->connections.front().to == Endpoint{{"volume"}, "in"});
    auto invalid = load_patch("tests/fixtures/patches/invalid-connection.json", catalog);
    check(!invalid && invalid.error().code == PatchError::invalid_endpoint &&
          invalid.error().path == "/connections/0/to");
    const auto parameter = [&](std::string_view key) {
        std::string input(source);
        input.insert(input.find("}]"), ",\"parameters\":{\"" + std::string(key) + "\":24000}");
        return read_patch(input, catalog);
    };
    auto high = parameter("frequency");
    check(!high && high.error().code == PatchError::invalid_parameter &&
          high.error().path == "/nodes/0/parameters/frequency");
    auto unknown = parameter("pitch");
    check(!unknown && unknown.error().code == PatchError::unknown_parameter);
    std::string overflow(source);
    overflow.replace(overflow.find("\"0\""), 3, "\"18446744073709551616\"");
    auto invalid_seed = read_patch(overflow, catalog);
    check(!invalid_seed && invalid_seed.error().code == PatchError::invalid_number);
}
} // namespace
int main()
try
{
    auto catalog = sonus::builtin_catalog();
    bounded_input(catalog);
    rejects_bad_documents(catalog);
    resolves_authored_settings(catalog);
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
