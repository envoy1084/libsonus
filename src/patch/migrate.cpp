#include "document.hpp"

namespace sonus::patch_detail {
std::vector<std::string> migrate(Json &document) {
  // Version zero is a test dialect. All other versions pass through to strict decoding.
  if (!document.contains("version") || document.at("version") != 0)
    return {};
  std::vector<std::string> log{"Upgraded patch version 0 to 1"};
  document["version"] = 1;
  auto nodes = document.find("nodes");
  if (nodes == document.end() || !nodes->is_array())
    return log;
  for (std::size_t i = 0; i < nodes->size(); ++i) {
    auto &node = nodes->at(i);
    if (!node.contains("type") || node.at("type") != "sonus.effect.gain" ||
        !node.contains("version") || node.at("version") != 1)
      continue;
    if (!node.contains("parameters"))
      node["parameters"] = Json::object();
    auto &parameters = node.at("parameters");
    if (parameters.is_object() && !parameters.contains("gain")) {
      parameters["gain"] = 0.25;
      log.push_back("/nodes/" + std::to_string(i) +
                    "/parameters/gain retained legacy default 0.25");
    }
  }
  return log;
}
} // namespace sonus::patch_detail
