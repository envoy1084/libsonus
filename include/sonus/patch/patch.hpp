#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <sonus/automation/lane.hpp>
#include <sonus/automation/smoothing.hpp>
#include <sonus/core/types.hpp>
#include <sonus/modulation/routing.hpp>
#include <string>
#include <vector>

namespace sonus
{
inline constexpr std::uint32_t patch_version = 0;

struct NodeId
{
    std::string value;
    bool operator==(const NodeId &) const = default;
};

struct Endpoint
{
    NodeId node;
    std::string port;
    bool operator==(const Endpoint &) const = default;
};

struct Connection
{
    Endpoint from;
    Endpoint to;
    bool operator==(const Connection &) const = default;
};

struct PatchNode
{
    NodeId id;
    std::string type;
    std::uint32_t version{};
    // Missing entries inherit the default for this processor revision.
    std::map<std::string, double> parameters;
    std::optional<std::string> label;
    bool operator==(const PatchNode &) const = default;
};

struct ParameterEvent
{
    FrameIndex frame{};
    NodeId node;
    std::string parameter;
    double value{};
    Transition smoothing{};
    bool operator==(const ParameterEvent &) const = default;
};

struct Patch
{
    std::uint32_t version{patch_version};
    std::uint64_t seed{};
    std::uint32_t sample_rate{48000};
    ChannelCount channels{2};
    std::vector<PatchNode> nodes;
    std::vector<Connection> connections;
    Endpoint output;
    // Opaque JSON objects on the wire. Hosts can preserve them without a JSON dependency.
    std::optional<std::string> metadata_json;
    std::optional<std::string> extensions_json;
    std::vector<ParameterEvent> events{};
    std::vector<AutomationLane> automation{};
    std::vector<Macro> macros{};
    std::vector<ControlSource> controls{};
    std::vector<ModulationRoute> routes{};
    bool operator==(const Patch &) const = default;
};
} // namespace sonus
