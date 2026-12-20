#include "extract.hpp"
#include "output.hpp"
#include "verify.hpp"
#include <algorithm>
#include <bzlib.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <unistd.h>

namespace deltaelf {
namespace {
  struct Stream {
    FILE*   file;
    BZFILE* bz;
    int     status = BZ_OK;

    Offset limit;
    Stream(const char* path, Offset start, Offset end)
        : limit(end) {
      file = fopen(path, "rb");
      if (!file) {
        fail(path);
      }
      if (fseeko(file, start, SEEK_SET)) {
        fclose(file);
        fail("patch seek");
      }
      bz = BZ2_bzReadOpen(&status, file, 0, 1, nullptr, 0);
      if (status != BZ_OK) {
        fclose(file);
        check(false, "cannot initialize bzip2");
      }
    }
    ~Stream() {
      BZ2_bzReadClose(&status, bz);
      fclose(file);
    }
    void read(Byte* dst, int size) {
      check(status == BZ_OK, "short bzip2 stream");
      int got = BZ2_bzRead(&status, bz, dst, size);
      check((status == BZ_OK || status == BZ_STREAM_END) && got == size,
          "damaged or truncated bzip2 stream");
    }
    void finish() {
      if (status != BZ_STREAM_END) {
        Byte tail;
        int  got = BZ2_bzRead(&status, bz, &tail, 1);
        check(status == BZ_STREAM_END && got == 0, "unexpected bzip2 data");
      }
      void* unused = nullptr;
      int   count  = 0;
      BZ2_bzReadGetUnused(&status, bz, &unused, &count);
      check(status == BZ_OK && ftello(file) - count == limit,
          "incorrect bzip2 stream boundary");
    }
  };

  void reconstruct(const char* base, const char* patch, Header header, int fd) {
    std::ifstream old(base, std::ios::binary | std::ios::ate);
    Offset        length = old.tellg();
    check(length >= 0, "cannot read base");
    std::ifstream payload(patch, std::ios::binary | std::ios::ate);
    Offset        end   = payload.tellg();
    Offset        start = header.payload_offset;
    check(end >= start && end - start >= 32, "short BSDIFF40 header");
    Byte h[32];
    check(payload.seekg(start).read(reinterpret_cast<char*>(h), 32)
          && !std::memcmp(h, "BSDIFF40", 8));
    Offset c = number(h + 8), d = number(h + 16), left = number(h + 24);
    check(left > 0 && Size(left) == header.target.size,
        "inconsistent target size");
    start += 32;
    check(c > 0 && c <= end - start && d > 0 && d < end - start - c);

    Stream ctrl(patch, start, start + c), diff(patch, start + c, start + c + d),
        extra(patch, start + c + d, end);
    Block  data, source;
    Offset pos = 0;
    while (left) {
      Byte triple[24];
      ctrl.read(triple, 24);
      Offset add = number(triple), copy = number(triple + 8),
             seek = number(triple + 16);
      check(add >= 0 && add <= left && copy >= 0 && copy <= left - add);
      left -= add + copy;

      // Add differences modulo 256. Base bytes outside the file count as zero.
      while (add) {
        int n = std::min<Offset>(add, data.size());
        diff.read(data.data(), n);
        Offset end;
        check(!__builtin_add_overflow(pos, n, &end));
        Offset lo = std::max<Offset>(pos, 0), hi = std::min(end, length);
        if (lo < hi) {
          old.seekg(lo);
          check(bool(old.read(reinterpret_cast<char*>(source.data()), hi - lo)),
              "base read failed");
          for (Offset i = 0; i < hi - lo; ++i) {
            data[lo - pos + i] += source[i];
          }
        }
        write_all(fd, data.data(), n);
        pos = end;
        add -= n;
      }
      while (copy) {
        int n = std::min<Offset>(copy, data.size());
        extra.read(data.data(), n);
        write_all(fd, data.data(), n);
        copy -= n;
      }
      check(!__builtin_add_overflow(pos, seek, &pos));
    }
    ctrl.finish();
    diff.finish();
    extra.finish();
  }

} // namespace

void extract(const char* base, const char* patch, const char* destination) {
  Header header = read_header(patch, Operation::Extract);
  verify(header.base, base);
  Output out(destination);
  reconstruct(base, patch, header, out.fd);
  verify(header.target, out.fd);
  char magic[4];
  check(pread(out.fd, magic, 4, 0) == 4 && !std::memcmp(magic, "\177ELF", 4),
      "result is not ELF");
  out.publish(destination, 0700);
}
} // namespace deltaelf
