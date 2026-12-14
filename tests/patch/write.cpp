#include "check.hpp"
#include <cstdio>
#include <exception>
#include <filesystem>
#include <limits>
#include <random>
#include <sonus/automation/lane.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <sonus/patch/writer.hpp>
#include <string>

namespace
{
using namespace sonus;
namespace fs = std::filesystem;

void round_trip_preserves_edits_and_order(const Registry &catalog, Patch patch)
{
    patch.nodes.front().parameters.erase("frequency");
    patch.nodes.front().label = "A \"quoted\" tone\n♫";
    auto second = patch.nodes.back();
    second.id.value = "second";
    patch.nodes.push_back(second);
    patch.connections.insert(patch.connections.begin(), Connection{{{"volume"}, "out"}, {{"second"}, "in"}});
    patch.output.node.value = "second";
    auto encoded = write_patch(patch, catalog);
    check(encoded.has_value());
    auto reopened = read_patch(*encoded, catalog);
    check(reopened && *reopened == patch);
    auto again = write_patch(*reopened, catalog);
    check(again && *again == *encoded);
    auto duplicate = patch;
    duplicate.nodes.back().id = patch.nodes.front().id;
    auto conflict = write_patch(duplicate, catalog);
    check(!conflict && conflict.error().code == PatchError::duplicate_node && conflict.error().path == "/nodes/2/id");
    auto unknown = patch;
    unknown.nodes[1].type = "vendor.unavailable";
    auto missing = write_patch(unknown, catalog);
    check(!missing && missing.error().code == PatchError::unknown_processor && missing.error().path == "/nodes/1/type");
    patch.nodes.back().version = 2;
    auto unsupported = write_patch(patch, catalog);
    check(!unsupported && unsupported.error().code == PatchError::unsupported_revision &&
          unsupported.error().path == "/nodes/2/version");
}

void saves_only_valid_replacements(const Registry &catalog, Patch patch)
{
    const auto dir = fs::temp_directory_path() / ("sonus-save-" + std::to_string(std::random_device{}()));
    check(fs::create_directory(dir));
    const auto file = dir / "test.sonus.json";
    check(save_patch(file, patch, catalog).has_value());
    auto automation = patch;
    automation.events = {{7, {"volume"}, "gain", 1}};
    check(save_patch(file, automation, catalog, {.events = 0}).error().code == PatchError::event_limit);
    automation.events[0].value = std::numeric_limits<double>::quiet_NaN();
    check(save_patch(file, automation, catalog).error().code == PatchError::invalid_number);
    automation.events.clear();
    automation.automation = {{"fade", "volume", "gain", {{0, std::numeric_limits<double>::infinity()}}}};
    check(save_patch(file, automation, catalog).error().code == PatchError::invalid_parameter);
    check(load_patch(file, catalog).value() == patch);
    auto revised = patch;
    revised.seed = 42;
    check(save_patch(file, revised, catalog, {.nodes = 1}).error().code == PatchError::limit);
    revised.nodes.front().label = "\xff";
    check(save_patch(file, revised, catalog).error().code == PatchError::syntax);
    check(load_patch(file, catalog).value() == patch);
    patch.seed = 13;
    check(save_patch(file, patch, catalog).has_value());
    auto invalid = patch;
    invalid.nodes[1].parameters["gain"] = std::numeric_limits<double>::infinity();
    auto result = save_patch(file, invalid, catalog);
    check(!result && result.error().code == PatchError::invalid_number);
    auto original = load_patch(file, catalog);
    check(original && *original == patch);
    auto failed = save_patch(dir, patch, catalog);
    check(!failed && failed.error().code == PatchError::io);
    check(fs::remove(file) && fs::remove(dir));
}
} // namespace
int main()
try
{
    auto catalog = sonus::builtin_catalog();
    auto tone = sonus::load_patch("examples/tone.sonus.json", catalog);
    check(tone && tone->extensions_json == R"({"example.editor":{"zoom":1.25}})");
    round_trip_preserves_edits_and_order(catalog, *tone);
    saves_only_valid_replacements(catalog, *tone);
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
