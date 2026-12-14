#include <sonus/audio/prepared_buffer.hpp>
#include <sonus/processing/builtins.hpp>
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
  auto sine = sonus::make_sine();
  if (sine->prepare({48000, 2, 512}) != sonus::Status::ok ||
      sine->process({0, output}) != sonus::Status::ok || (*output.channel(0))[1] <= 0)
    return 1;
  return sonus::validate_io(output.read(), output) == sonus::Status::ok ? 0 : 1;
}
