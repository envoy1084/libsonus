#pragma once

#include <filesystem>
#include <fstream>
#include <ostream>
#include <system_error>

namespace sonus::io
{
// Only a fully closed file may acquire the requested destination name.
class OutputFile
{
  public:
    explicit OutputFile(const std::filesystem::path &destination);
    ~OutputFile();
    OutputFile(const OutputFile &) = delete;
    OutputFile &operator=(const OutputFile &) = delete;

    [[nodiscard]] std::ostream &stream() noexcept
    {
        return stream_;
    }
    [[nodiscard]] bool close();
    [[nodiscard]] std::error_code publish() const;
    [[nodiscard]] std::error_code replace();

  private:
    std::filesystem::path destination_;
    std::filesystem::path temporary_;
    std::ofstream stream_;
    bool owns_temporary_{};
};
} // namespace sonus::io
