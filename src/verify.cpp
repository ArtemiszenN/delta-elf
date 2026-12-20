#include "verify.hpp"
#include <cerrno>
#include <fcntl.h>
#include <memory>
#include <openssl/evp.h>
#include <sys/stat.h>
#include <unistd.h>

namespace deltaelf {
namespace {
  struct Input {
    int fd;
    explicit Input(const char* path)
        : fd(open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) {
      if (fd < 0) {
        fail(path);
      }
    }
    ~Input() { close(fd); }
  };
  Size file_size(int fd) {
    struct stat st {};
    if (fstat(fd, &st)) {
      fail("stat");
    }
    check(S_ISREG(st.st_mode) && st.st_size >= 0, "expected a regular file");
    return st.st_size;
  }

  Digest sha256(int fd, Size size) {
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(
        EVP_MD_CTX_new(), EVP_MD_CTX_free);
    check(ctx && EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) == 1,
        "SHA-256 initialization failed");
    Block  buffer;
    Offset pos = 0;
    while (true) {
      ssize_t n = pread(fd, buffer.data(), buffer.size(), pos);
      if (n < 0 && errno == EINTR) {
        continue;
      }
      if (n < 0) {
        fail("read for SHA-256");
      }
      if (!n) {
        break;
      }
      check(Size(n) <= size - Size(pos), "file grew during hashing");
      check(EVP_DigestUpdate(ctx.get(), buffer.data(), n) == 1,
          "SHA-256 update failed");
      pos += n;
    }
    check(Size(pos) == size, "short file during hashing");
    Digest   digest;
    unsigned length = 0;
    check(EVP_DigestFinal_ex(ctx.get(), digest.data(), &length) == 1
              && length == digest.size(),
        "SHA-256 finalization failed");
    return digest;
  }
} // namespace
Identity identify(const char* path) {
  Input file(path);
  Size  size = file_size(file.fd);
  return {size, sha256(file.fd, size)};
}
void verify(const Identity& expected, int fd) {
  check(file_size(fd) == expected.size, "file size mismatch");
  check(sha256(fd, expected.size) == expected.digest, "SHA-256 mismatch");
}
void verify(const Identity& expected, const char* path) {
  Input file(path);
  verify(expected, file.fd);
}
Size verify(const char* patch, const char* file) {
  Header header = read_header(patch, Operation::VerifyTarget);
  verify(header.target, file);
  return header.target.size;
}
} // namespace deltaelf
