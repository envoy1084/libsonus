#pragma once
#include <cstddef>
#include <exception>
#include <nlohmann/json.hpp>
#include <sonus/catalog/registry.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <string_view>
#include <utility>

namespace sonus::patch_detail
{
using Json = nlohmann::json;
void decode_modulation(Patch &patch, const Json &root);
void encode_modulation(const Patch &patch, Json &root);
struct Rejection final : std::exception
{
    explicit Rejection(PatchDiagnostic diagnostic) : issue(std::move(diagnostic))
    {
    }
    PatchDiagnostic issue;
    const char *what() const noexcept override
    {
        return issue.message.c_str();
    }
};
inline constexpr std::size_t max_document_bytes = 16'777'216;
[[nodiscard]] std::string child(std::string parent, std::string_view key);
[[noreturn]] void reject(PatchError code, std::string path, std::string message);
[[nodiscard]] Json parse(std::string_view document, const PatchLimits &limits);
[[nodiscard]] Patch decode(const Json &root, const Registry &registry);
} // namespace sonus::patch_detail
