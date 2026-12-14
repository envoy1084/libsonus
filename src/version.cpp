#include <sonus/version.hpp>

namespace sonus
{
std::string_view version() noexcept
{
    return SONUS_VERSION;
}
} // namespace sonus
