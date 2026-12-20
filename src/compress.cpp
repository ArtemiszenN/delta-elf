#include "compress.hpp"
#include "output.hpp"
#include "verify.hpp"
#include <bsdiff.h>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace deltaelf {
namespace {
  struct PatchStreams {
    bsdiff_stream       base {}, target {}, patch {};
    bsdiff_patch_packer packer {};

    ~PatchStreams() {
      bsdiff_close_patch_packer(&packer);
      bsdiff_close_stream(&patch);
      bsdiff_close_stream(&target);
      bsdiff_close_stream(&base);
    }
  };

  void open_elf(const char* path, bsdiff_stream& stream) {
    check(bsdiff_open_file_stream(BSDIFF_MODE_READ, path, &stream)
              == BSDIFF_SUCCESS,
        path);
    char   magic[4];
    size_t count = 0;
    check(
        stream.read(stream.state, magic, sizeof magic, &count) == BSDIFF_SUCCESS
            && count == sizeof magic && std::memcmp(magic, "\177ELF", 4) == 0,
        "expected ELF input");
    check(stream.seek(stream.state, 0, BSDIFF_SEEK_SET) == BSDIFF_SUCCESS,
        "cannot rewind input");
  }

  void generate_patch(const char* base, const char* target, const char* path) {
    PatchStreams streams;
    open_elf(base, streams.base);
    open_elf(target, streams.target);
    check(bsdiff_open_file_stream(BSDIFF_MODE_WRITE, path, &streams.patch)
              == BSDIFF_SUCCESS,
        "cannot open patch output");
    check(bsdiff_open_bz2_patch_packer(
              BSDIFF_MODE_WRITE, &streams.patch, &streams.packer)
              == BSDIFF_SUCCESS,
        "cannot create BSDIFF40 writer");

    bsdiff_ctx ctx {};
    ctx.log_error = [](void*, const char* message) {
      std::fprintf(stderr, "%s\n", message);
    };
    check(bsdiff(&ctx, &streams.base, &streams.target, &streams.packer)
              == BSDIFF_SUCCESS,
        "patch generation failed");
  }

} // namespace

void compress(const char* base, const char* target, const char* destination) {
  Identity original = identify(base);
  Identity result   = identify(target);

  Output out(destination);
  write_header(out.fd, original, result);

  Output patch(destination);
  generate_patch(base, target, patch.path.c_str());
  std::ifstream in(patch.path, std::ios::binary);
  Byte          h[32];
  check(in.read(reinterpret_cast<char*>(h), 32)
            && !std::memcmp(h, "BSDIFF40", 8) && number(h + 24) > 0
            && Size(number(h + 24)) == result.size,
      "unexpected BSDIFF40 output");

  in.seekg(0);
  Block buffer;
  while (in.read(reinterpret_cast<char*>(buffer.data()), buffer.size())
         || in.gcount()) {
    write_all(out.fd, buffer.data(), in.gcount());
  }
  check(in.eof() && !in.bad(), "cannot copy patch");
  out.publish(destination, 0600);
}
} // namespace deltaelf
