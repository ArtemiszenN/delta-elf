# Delta ELF

Build with GNU Make, CMake 3.18+, Git, C and C++17 compilers, and OpenSSL development headers and libcrypto. Run `make` from the project root. The first build fetches a pinned revision of [zhuyie/bsdiff](https://github.com/zhuyie/bsdiff/tree/9f9d1ae5de0fdcf4e45eb2f78d7083e5b1ddfaa1) and links it statically into the compressor. For offline builds, place that revision in `.deps/bsdiff/`. The tools require no Python runtime.

```sh
make
./delf-compress /bin/true /bin/echo demo.deltaelf
./delf-extract /bin/true demo.deltaelf ./demo
./delf-verify demo.deltaelf ./demo
./demo hello rat
```

Use new destinations for compression and extraction. Regenerate any prototype raw BSDIFF40 patches with the current compressor. See [Delta ELF 1.0](deltaelf_format.md) for the binary layout.

- Compression writes a 136-byte header and the library-generated BSDIFF40 payload. Both go directly into one temporary output file, which is published after the patch header is checked.
- Extraction verifies the base and reconstructed target using file sizes and SHA-256. It publishes the executable with mode 0700 only after verification.
- Verification checks the supplied target against the header independently of the base and payload. Use trusted containers. The embedded hashes do not authenticate the publisher.

Keep inputs unchanged while the tools run. Exit codes are 0 for success, 1 for failure and 2 for usage errors.

## Source layout

The five header and implementation pairs in `src/` build into `build/libdeltaelf.a`. The entry points in `src/cli/` handle arguments, messages and exit codes. Link the CMake target `deltaelf` to use the library with its dependencies.
## License

Delta ELF is available under the [MIT + NO CLAUDE License (MITNC-1.0)](LICENSE). Third-party dependencies retain their own licenses.
