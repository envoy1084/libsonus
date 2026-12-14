#pragma once
#include <cstddef>
#include <sonus/catalog/descriptor.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/graph/validation.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <string>
#include <vector>

namespace sonus::graph_detail
{
struct Link
{
    std::size_t producer;
    std::size_t source_port;
    std::size_t target_port;
    std::size_t route;
};
struct Node
{
    std::size_t source;
    const NodeDescriptor *type;
    std::vector<double> settings{};
    std::vector<Link> inputs{};
    bool active{};
};
// Borrow descriptors and the editable patch only during compilation.
struct Graph
{
    const Patch &patch;
    GraphOptions options;
    GraphReport report{};
    std::vector<Node> nodes{};
    std::size_t output{};
    std::size_t output_port{};
    void report_issue(GraphDiagnostic diagnostic);
    void error(PatchError code, std::string path, std::string message, std::string suggestion);
};
void resolve(Graph &graph, const Registry &registry);
} // namespace sonus::graph_detail
