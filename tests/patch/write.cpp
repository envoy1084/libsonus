#include "check.hpp"
#include <limits>
#include <random>
#include <sonus/audio/prepared_buffer.hpp>
#include <sonus/patch/writer.hpp>
#include <sonus/processing/builtins.hpp>

namespace {
using namespace sonus;
namespace fs = std::filesystem;

void migration_preserves_amplitude(const Registry &catalog) {
  auto legacy = load_patch("tests/fixtures/patches/legacy-v0.json", catalog);
  check(legacy && legacy->migrations.size() == 2);
  const auto &patch = legacy->patch;
  check(patch.version == 1);
  const auto &settings = patch.nodes[0].parameters;
  auto sine = make_sine({settings.at("frequency"), settings.at("amplitude")});
  auto gain = make_gain({patch.nodes[1].parameters.at("gain")});
  RenderSpec spec{patch.sample_rate, patch.channels, 4};
  auto buffer = PreparedBuffer::create(spec);
  check(buffer && sine->prepare(spec) == Status::ok && gain->prepare(spec) == Status::ok);
  auto block = buffer->block();
  check(sine->process({0, block}) == Status::ok);
  std::array inputs{block.read()};
  check(gain->process({0, block, inputs}) == Status::ok);
  check((*block.channel(0))[1] == 0.125F && (*block.channel(1))[3] == -0.125F);
  auto encoded = write_patch(patch, catalog);
  check(encoded.has_value());
  auto reopened = read_patch(*encoded, catalog);
  check(reopened && reopened->migrations.empty() && reopened->patch == patch);
}

void round_trip_preserves_edits_and_order(const Registry &catalog, Patch patch) {
  patch.nodes.front().parameters.erase("frequency");
  patch.nodes.front().label = "A \"quoted\" tone\n♫";
  auto second = patch.nodes.back();
  second.id.value = "second";
  patch.nodes.push_back(second);
  patch.connections.insert(patch.connections.begin(),
                           Connection{{{"volume"}, "out"}, {{"second"}, "in"}});
  patch.output.node.value = "second";
  auto encoded = write_patch(patch, catalog);
  check(encoded.has_value());
  auto reopened = read_patch(*encoded, catalog);
  check(reopened && reopened->patch == patch);
  auto again = write_patch(reopened->patch, catalog);
  check(again && *again == *encoded);
  auto duplicate = patch;
  duplicate.nodes.back().id = patch.nodes.front().id;
  auto conflict = write_patch(duplicate, catalog);
  check(!conflict && conflict.error().code == PatchError::duplicate_node &&
        conflict.error().path == "/nodes/2/id");
  auto unknown = patch;
  unknown.nodes[1].type = "vendor.unavailable";
  auto missing = write_patch(unknown, catalog);
  check(!missing && missing.error().code == PatchError::unknown_processor &&
        missing.error().path == "/nodes/1/type");
  patch.nodes.back().version = 2;
  auto unsupported = write_patch(patch, catalog);
  check(!unsupported && unsupported.error().code == PatchError::unsupported_revision &&
        unsupported.error().path == "/nodes/2/version");
}

void saves_only_valid_replacements(const Registry &catalog, Patch patch) {
  const auto dir =
      fs::temp_directory_path() / ("sonus-save-" + std::to_string(std::random_device{}()));
  check(fs::create_directory(dir));
  const auto file = dir / "test.sonus.json";
  check(save_patch(file, patch, catalog).has_value());
  patch.seed = 13;
  check(save_patch(file, patch, catalog).has_value());
  auto invalid = patch;
  invalid.nodes[1].parameters["gain"] = std::numeric_limits<double>::infinity();
  auto result = save_patch(file, invalid, catalog);
  check(!result && result.error().code == PatchError::invalid_number);
  auto original = load_patch(file, catalog);
  check(original && original->patch == patch);
  auto failed = save_patch(dir, patch, catalog);
  check(!failed && failed.error().code == PatchError::io);
  check(fs::remove(file) && fs::remove(dir));
}
} // namespace
int main() try {
  auto catalog = sonus::builtin_catalog();
  migration_preserves_amplitude(catalog);
  auto tone = sonus::load_patch("examples/tone.sonus.json", catalog);
  check(tone && tone->patch.extensions_json == R"({"example.editor":{"zoom":1.25}})");
  round_trip_preserves_edits_and_order(catalog, tone->patch);
  saves_only_valid_replacements(catalog, tone->patch);
} catch (const std::exception &error) {
  std::fprintf(stderr, "%s\n", error.what());
  return 1;
}
