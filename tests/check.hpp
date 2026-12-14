#pragma once

#include <cstdio>
#include <cstdlib>
#include <source_location>

inline void check(bool condition, std::source_location where = std::source_location::current())
{
    if (!condition)
    {
        std::fprintf(stderr, "%s:%u: check failed in %s\n", where.file_name(), static_cast<unsigned>(where.line()),
                     where.function_name());
        std::exit(EXIT_FAILURE);
    }
}
