#include <sonus/version.hpp>

#include <iostream>

int main(int argc, char **argv) {
  const auto version = sonus::version();
  std::cout << version << '\n';
  return argc == 2 && version == argv[1] ? 0 : 1;
}
