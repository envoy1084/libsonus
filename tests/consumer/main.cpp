#include <sonus/audio/prepared_buffer.hpp>
#include <sonus/version.hpp>

#include <iostream>

int main(int argc, char **argv) {
  const auto version = sonus::version();
  std::cout << version << '\n';
  if (argc != 2 || version != argv[1])
    return 1;
  auto buffer = sonus::PreparedBuffer::create({48'000, 2, 512});
  if (!buffer)
    return 1;
  auto output = buffer->block();
  output.clear();
  return sonus::validate_io(output.read(), output) == sonus::Status::ok ? 0 : 1;
}
