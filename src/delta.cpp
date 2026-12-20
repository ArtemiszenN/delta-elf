#include "delta.hpp"
#include <cerrno>
#include <cstring>
#include <fstream>
#include <system_error>
#include <unistd.h>
#include <vector>

namespace deltaelf {
[[noreturn]] void fail(const char* what) {
  throw std::system_error(errno, std::generic_category(), what);
}

void check(bool ok, const char* message) {
  if (!ok) {
    throw std::runtime_error(message);
  }
}

// BSDIFF40 uses little-endian sign-magnitude integers.
Offset number(const Byte* p) {
  Offset n = p[7] & 127;
  for (int i = 6; i >= 0; --i) {
    n = n * 256 + p[i];
  }
  return p[7] & 128 ? -n : n;
}

void write_all(int fd, const Byte* data, std::size_t size) {
  while (size) {
    ssize_t n = write(fd, data, size);
    if (n < 0 && errno == EINTR) {
      continue;
    }
    if (n < 0) {
      fail("write");
    }
    check(n > 0, "short write");
    data += n;
    size -= n;
  }
}

namespace {
  constexpr Size          prefix   = 18;
  constexpr std::uint16_t critical = 0x8000;
  enum Field : std::uint16_t {
    PatchAlgorithm = 1,
    HashAlgorithm,
    BaseSize,
    TargetSize,
    BaseDigest,
    TargetDigest
  };
  constexpr Byte bsdiff40 = 1, sha256 = 1;

  Size decode(const Byte* bytes, unsigned width) {
    Size result = 0;
    while (width) {
      result = (result << 8) | bytes[--width];
    }
    return result;
  }

  void append(std::vector<Byte>& bytes, Size value, unsigned width) {
    for (unsigned i = 0; i < width; ++i) {
      bytes.push_back(static_cast<Byte>(value));
      value >>= 8;
    }
  }
} // namespace

void write_header(int fd, const Identity& base, const Identity& target) {
  std::vector<Byte> fields;
  auto              descriptor = [&](Field id, unsigned length) {
    append(fields, critical | id, 2);
    append(fields, length, 4);
  };
  descriptor(PatchAlgorithm, 1);
  fields.push_back(bsdiff40);
  descriptor(HashAlgorithm, 1);
  fields.push_back(sha256);
  descriptor(BaseSize, 8);
  append(fields, base.size, 8);
  descriptor(TargetSize, 8);
  append(fields, target.size, 8);
  descriptor(BaseDigest, base.digest.size());
  fields.insert(fields.end(), base.digest.begin(), base.digest.end());
  descriptor(TargetDigest, target.digest.size());
  fields.insert(fields.end(), target.digest.begin(), target.digest.end());

  std::vector<Byte> start {'D', 'E', 'L', 'T', 'A', 'E', 'L', 'F', 1, 0};
  append(start, prefix + fields.size(), 8);
  write_all(fd, start.data(), start.size());
  write_all(fd, fields.data(), fields.size());
}

Header read_header(const char* path, Operation operation) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  Offset        size = in.tellg();
  check(size >= Offset(prefix), "missing or short Delta ELF file");
  in.seekg(0);
  auto read = [&](Byte* dst, unsigned length) {
    check(bool(in.read(reinterpret_cast<char*>(dst), length)),
        "truncated header");
  };
  Byte start[prefix];
  read(start, prefix);
  check(!std::memcmp(start, "DELTAELF", 8), "expected DELTAELF magic");
  check(start[8] == 1, "unsupported Delta ELF major version");
  Header header {};
  header.payload_offset = decode(start + 10, 8);
  check(header.payload_offset >= prefix && header.payload_offset < Size(size),
      "invalid header size");

  // Bound each read by subtraction. Unknown optional values never need a
  // buffer.
  Size left = header.payload_offset - prefix;
  bool seen[7] {};
  while (left) {
    Byte desc[6];
    check(left >= sizeof desc, "incomplete field descriptor");
    read(desc, sizeof desc);
    left -= sizeof desc;
    unsigned type = decode(desc, 2), length = decode(desc + 2, 4);
    unsigned id = type & (critical - 1);
    check(id != 0, "reserved field ID");
    check(length <= left, "field exceeds header");
    left -= length;
    if (id > TargetDigest) {
      check(!(type & critical), "unknown critical field");
      check(
          bool(in.seekg(length, std::ios::cur)), "cannot skip optional field");
      continue;
    }
    check(type & critical, "v1 field missing critical bit");
    check(!seen[id], "duplicate field");
    seen[id]                    = true;
    constexpr unsigned widths[] = {0, 1, 1, 8, 8, 32, 32};
    check(length == widths[id], "invalid field length");
    Byte value[32];
    read(value, length);
    switch (id) {
    case PatchAlgorithm:
      check(value[0] == bsdiff40, "unsupported patch algorithm");
      break;
    case HashAlgorithm:
      check(value[0] == sha256, "unsupported hash algorithm");
      break;
    case BaseSize:
      header.base.size = decode(value, 8);
      break;
    case TargetSize:
      header.target.size = decode(value, 8);
      break;
    case BaseDigest:
      std::memcpy(header.base.digest.data(), value, length);
      break;
    case TargetDigest:
      std::memcpy(header.target.digest.data(), value, length);
      break;
    }
  }
  check(seen[HashAlgorithm] && seen[TargetSize] && seen[TargetDigest],
      "missing target verification field");
  if (operation == Operation::Extract) {
    check(seen[PatchAlgorithm] && seen[BaseSize] && seen[BaseDigest],
        "missing extraction field");
  }
  return header;
}
} // namespace deltaelf
