#pragma once
#include <nlohmann/json.hpp>
#include <sonus/patch/reader.hpp>

namespace sonus::patch_detail {
using Json = nlohmann::json;
struct Rejection final : std::exception {
  explicit Rejection(PatchDiagnostic diagnostic) : issue(std::move(diagnostic)) {}
  PatchDiagnostic issue;
  const char *what() const noexcept override { return issue.message.c_str(); }
};
inline constexpr std::size_t max_document_bytes = 16'777'216;
[[nodiscard]] std::string child(std::string parent, std::string_view key);
[[noreturn]] void reject(PatchError code, std::string path, std::string message);
[[nodiscard]] Json parse(std::string_view document, const PatchLimits &limits);
[[nodiscard]] std::vector<std::string> migrate(Json &document);
[[nodiscard]] Patch decode(const Json &root, const Registry &registry);
} // namespace sonus::patch_detail
