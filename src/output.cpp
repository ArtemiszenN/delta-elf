#include "output.hpp"
#include "delta.hpp"
#include <cstdlib>
#include <sys/stat.h>
#include <unistd.h>

namespace deltaelf {
Output::Output(const char* name)
    : path(std::string(name) + ".tmp.XXXXXX") {
  fd = mkstemp(path.data());
  if (fd < 0) {
    fail("create temporary output");
  }
}
Output::~Output() {
  if (fd >= 0) {
    close(fd);
  }
  unlink(path.c_str());
}
void Output::publish(const char* name, mode_t mode) {
  if (fchmod(fd, mode)) {
    fail("chmod");
  }
  int rc = close(fd);
  fd     = -1;
  if (rc) {
    fail("close output");
  }
  if (link(path.c_str(), name)) {
    fail(name);
  }
}

} // namespace deltaelf
