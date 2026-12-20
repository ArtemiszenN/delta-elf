#pragma once
#include <string>
#include <sys/types.h>

namespace deltaelf {
// Build beside the destination so link() can publish without overwriting.
struct Output {
  std::string path;
  int         fd;
  explicit Output(const char* name);
  Output(const Output&)            = delete;
  Output& operator=(const Output&) = delete;
  ~Output();
  void publish(const char* name, mode_t mode);
};
} // namespace deltaelf
