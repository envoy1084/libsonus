#pragma once
#include <string_view>
namespace sonus::detail
{
inline bool identifier(std::string_view id, bool dotted = false)
{
    bool first = true;
    for (char ch : id)
    {
        if (ch >= 'a' && ch <= 'z')
            first = false;
        else if (!first && ch == '.' && dotted)
            first = true;
        else if (first || (ch != '_' && (ch < '0' || ch > '9')))
            return false;
    }
    return !first;
}

} // namespace sonus::detail
