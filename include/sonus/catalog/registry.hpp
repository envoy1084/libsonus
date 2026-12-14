#pragma once
#include <expected>
#include <sonus/catalog/descriptor.hpp>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sonus
{
struct DescriptorError
{
    std::string path;
    std::string reason;
};

class Registry
{
  public:
    [[nodiscard]] std::expected<void, DescriptorError> add(NodeDescriptor node);
    // Successful additions may invalidate all borrowed descriptors.
    [[nodiscard]] std::span<const NodeDescriptor> nodes() const noexcept
    {
        return nodes_;
    }
    [[nodiscard]] const NodeDescriptor *find(std::string_view id) const noexcept;

  private:
    std::vector<NodeDescriptor> nodes_;
};
[[nodiscard]] Registry builtin_catalog();
} // namespace sonus
