#include "extract.hpp"
#include <cstdio>
#include <exception>

int main(int argc, char** argv) try {
  if (argc != 4) {
    std::fprintf(stderr, "usage: delf-extract BASE PATCH.deltaelf OUTPUT\n");
    return 2;
  }
  deltaelf::extract(argv[1], argv[2], argv[3]);
  return 0;
} catch (const std::exception& e) {
  std::fprintf(stderr, "delf-extract: %s\n", e.what());
  return 1;
}
