#include "document.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <fstream>
#include <ios>
#include <sonus/catalog/registry.hpp>
#include <sonus/patch/patch.hpp>
#include <sonus/patch/reader.hpp>
#include <string_view>

namespace sonus
{
PatchResult<Patch> read_patch(std::string_view document, const Registry &registry, PatchLimits limits)
try
{
    auto root = patch_detail::parse(document, limits);
    if (auto it = root.find("events"); it != root.end() && it->size() > limits.events)
        patch_detail::reject(PatchError::event_limit, "/events", "Too many events");
    return patch_detail::decode(root, registry);
}
catch (const patch_detail::Rejection &error)
{
    return std::unexpected(error.issue);
}

PatchResult<Patch> load_patch(const std::filesystem::path &file, const Registry &registry, PatchLimits limits)
{
    std::ifstream input(file, std::ios::binary);
    if (!input)
        return std::unexpected(PatchDiagnostic{PatchError::io, {}, "Cannot open patch"});
    std::string document;
    const auto cap = std::min(limits.bytes, patch_detail::max_document_bytes);
    std::array<char, 8192> buffer{};
    for (;;)
    {
        const auto count = std::min(buffer.size(), cap - document.size() + 1);
        input.read(buffer.data(), static_cast<std::streamsize>(count));
        if (input.bad() || (!input && !input.eof()))
            return std::unexpected(PatchDiagnostic{PatchError::io, {}, "Cannot read patch"});
        const auto read = static_cast<std::size_t>(input.gcount());
        if (read > cap - document.size())
            return std::unexpected(PatchDiagnostic{PatchError::limit, {}, "Document exceeds byte limit"});
        document.append(buffer.data(), read);
        if (input.eof())
            break;
    }
    return read_patch(document, registry, limits);
}
} // namespace sonus
