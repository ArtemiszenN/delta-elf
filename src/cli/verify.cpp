#include "verify.hpp"
#include <cstdio>
#include <exception>

int main(int argc, char** argv) try {
  if (argc != 3) {
    std::fprintf(stderr, "usage: delf-verify PATCH.deltaelf OUTPUT\n");
    return 2;
  }
  auto size = deltaelf::verify(argv[1], argv[2]);
  std::printf("Size and SHA-256 match (%llu bytes)\n",
      static_cast<unsigned long long>(size));
  return 0;
} catch (const std::exception& e) {
  std::fprintf(stderr, "delf-verify: %s\n", e.what());
  return 1;
}
