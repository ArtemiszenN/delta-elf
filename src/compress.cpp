#include "compress.hpp"
#include "output.hpp"
#include "verify.hpp"
#include <bsdiff.h>
#include <cstdio>
#include <cstring>
#include <exception>
#include <unistd.h>

namespace deltaelf {
namespace {
  // The BSDIFF40 packer writes a placeholder, then rewinds to fill it in.
  // Its byte zero is the first byte after the serialized Delta ELF header.
  struct Payload {
    int                fd;
    Offset             start;
    std::exception_ptr error {};

    static int seek(void* state, Offset offset, int origin) {
      auto&  self = *static_cast<Payload*>(state);
      Offset position;
      if (origin != BSDIFF_SEEK_SET || offset < 0
          || __builtin_add_overflow(self.start, offset, &position)
          || lseek(self.fd, position, SEEK_SET) < 0) {
        return BSDIFF_FILE_ERROR;
      }
      return BSDIFF_SUCCESS;
    }

    static int write(void* state, const void* data, std::size_t size) {
      auto& self = *static_cast<Payload*>(state);
      try {
        write_all(self.fd, static_cast<const Byte*>(data), size);
        return BSDIFF_SUCCESS;
      } catch (...) {
        // Propagate the original error only after leaving the C library.
        self.error = std::current_exception();
        return BSDIFF_FILE_ERROR;
      }
    }
  };

  struct PatchStreams {
    bsdiff_stream       base {}, target {}, patch {};
    bsdiff_patch_packer packer {};

    ~PatchStreams() {
      bsdiff_close_patch_packer(&packer);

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

  void generate_patch(const char* base, const char* target, Payload& payload) {
    PatchStreams streams;
    open_elf(base, streams.base);
    open_elf(target, streams.target);
    // Output owns the descriptor. Raw writes have no userspace buffer to flush.
    streams.patch.state = &payload;
    streams.patch.seek  = Payload::seek;
    streams.patch.write = Payload::write;
    streams.patch.flush = [](void*) {
      return BSDIFF_SUCCESS;
    };
    check(bsdiff_open_bz2_patch_packer(
              BSDIFF_MODE_WRITE, &streams.patch, &streams.packer)
              == BSDIFF_SUCCESS,
        "cannot create BSDIFF40 writer");

    bsdiff_ctx ctx {};
    ctx.log_error = [](void*, const char* message) {
      std::fprintf(stderr, "%s\n", message);
    };
    int status = bsdiff(&ctx, &streams.base, &streams.target, &streams.packer);
    if (payload.error) {
      std::rethrow_exception(payload.error);
    }
    check(status == BSDIFF_SUCCESS, "patch generation failed");
  }

} // namespace

void compress(const char* base, const char* target, const char* destination) {
  Identity original = identify(base);
  Identity result   = identify(target);
  Output   out(destination);
  write_header(out.fd, original, result);
  Payload payload {out.fd, lseek(out.fd, 0, SEEK_CUR)};
  if (payload.start < 0) {
    fail("locate patch payload");
  }
  generate_patch(base, target, payload);

  Byte h[32];
  check(pread(out.fd, h, sizeof h, payload.start) == sizeof h
            && !std::memcmp(h, "BSDIFF40", 8) && number(h + 24) > 0
            && Size(number(h + 24)) == result.size,
      "unexpected BSDIFF40 output");
  out.publish(destination, 0600);
}
} // namespace deltaelf
