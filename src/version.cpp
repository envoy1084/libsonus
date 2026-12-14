#include <sonus/version.hpp>
#include <string_view>

namespace sonus
{
std::string_view version() noexcept
{
    return SONUS_VERSION;
}
} // namespace sonus
