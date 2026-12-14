#include "output_file.hpp"

#include <cstdio>
#include <filesystem>
#include <ios>
#include <random>
#include <string>
#include <system_error>

namespace sonus::io
{
namespace fs = std::filesystem;

OutputFile::OutputFile(const fs::path &destination) : destination_(destination)
{
    std::random_device entropy;
    temporary_ =
        destination.parent_path() / (".sonus-" + std::to_string(entropy()) + "-" + std::to_string(entropy()) + ".tmp");
    stream_.open(temporary_, std::ios::binary | std::ios::noreplace);
    owns_temporary_ = stream_.is_open();
}

OutputFile::~OutputFile()
{
    if (!owns_temporary_)
        return;
    if (stream_.is_open())
        stream_.close();
    std::error_code ec;
    fs::remove(temporary_, ec);
    if (ec)
        std::fprintf(stderr, "sonus: could not remove temporary output (error %d)\n", ec.value());
}

bool OutputFile::close()
{
    stream_.close();
    return !stream_.fail();
}

std::error_code OutputFile::publish() const
{
    if (!owns_temporary_ || stream_.is_open() || stream_.fail())
        return std::make_error_code(std::errc::io_error);
    // Creating a link fails if another process won the destination name.
    std::error_code ec;
    fs::create_hard_link(temporary_, destination_, ec);
    return ec;
}
std::error_code OutputFile::replace()
{
    if (!owns_temporary_ || stream_.is_open() || stream_.fail())
        return std::make_error_code(std::errc::io_error);
    std::error_code ec;
    fs::rename(temporary_, destination_, ec);
    if (!ec)
        owns_temporary_ = false;
    return ec;
}
} // namespace sonus::io
