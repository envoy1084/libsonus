#pragma once
namespace sonus::cli
{
enum class Exit
{
    success = 0,
    internal = 1,
    arguments = 2,
    configuration = 3,
    output = 4,
    cancelled = 130
};
} // namespace sonus::cli
