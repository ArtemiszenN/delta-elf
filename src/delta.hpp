#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace deltaelf {
using Byte   = unsigned char;
using Offset = std::int64_t;
using Block  = std::array<Byte, 65536>;

using Size   = std::uint64_t;
using Digest = std::array<Byte, 32>;
struct Identity {
  Size   size {};
  Digest digest {};
};
struct Header {
  Size     payload_offset {};
  Identity base, target;
};
enum class Operation { Extract, VerifyTarget };

[[noreturn]] void fail(const char* what);
void   check(bool ok, const char* message = "invalid BSDIFF40 patch");
Offset number(const Byte* p);
Header read_header(const char* path, Operation operation);
void   write_header(int fd, const Identity& base, const Identity& target);
void   write_all(int fd, const Byte* data, std::size_t size);
} // namespace deltaelf
