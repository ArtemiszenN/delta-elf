# Delta ELF 1.0

A `.deltaelf` file describes how to reconstruct a target ELF file from a specific base ELF file. It consists of an 18-byte prefix, a sequence of type-length-value (TLV) fields and one BSDIFF40 payload. The canonical v1.0 header occupies **136 bytes**.

All offsets and lengths count bytes. All container integers are unsigned and little-endian. There is no alignment padding, string terminator or footer. The payload keeps its own encoding.

## Fixed prefix

| Offset | Bytes | Meaning | v1.0 writer |
|---|---:|---|---|
| 0x00 | 8 | ASCII magic | `DELTAELF` |
| 0x08 | 1 | Major version | 1 |
| 0x09 | 1 | Minor version | 0 |
| 0x0A | 8 | Total header size H, including prefix and TLVs | 136 |

The first 18 bytes of a canonical file are

```text
44 45 4c 54 41 45 4c 46 01 00 88 00 00 00 00 00 00 00
```

H is the absolute offset of the first payload byte. Require 18 ≤ H < file size. A reader must reject incorrect magic, unsupported major versions and unrepresentable file offsets. A v1 reader accepts any minor version subject to the field rules below.

## Field encoding

Parse fields consecutively from offset 18 up to H. Each descriptor contains a 16-bit type followed by a 32-bit value length L. Exactly L bytes follow the descriptor. The descriptor itself occupies six bytes and is excluded from L.

Bit 15 of the type marks a critical field. The lower 15 bits identify the field. ID zero is reserved with either criticality. Unknown critical fields cause rejection. Skip unknown noncritical values by their declared length. Reject a known field with the wrong criticality, a duplicate known ID, a wrong length or an unsupported algorithm even when the operation does not need its value.

Before each descriptor, require at least six header bytes remaining. Subtract six, check L against the remaining count and subtract L before advancing. End exactly at H. This permits bounded parsing without allocating a buffer of size H or L. The implementation imposes no separate 1 MiB cap.

## Registry and canonical layout

Writers emit the six fields below in ascending type order. Readers accept any order. Offsets refer to descriptors in the canonical layout only.

| Offset | Type | Value bytes | Meaning |
|---|---|---:|---|
| 0x12 | 0x8001 | 1 | Patch algorithm, 0x01 for BSDIFF40 |
| 0x19 | 0x8002 | 1 | Hash algorithm, 0x01 for SHA-256 |
| 0x20 | 0x8003 | 8 | Base file size |
| 0x2E | 0x8004 | 8 | Target file size |
| 0x3C | 0x8005 | 32 | Base SHA-256 digest |
| 0x62 | 0x8006 | 32 | Target SHA-256 digest |
| 0x88 | — | to EOF | BSDIFF40 payload |

Both algorithm registries reserve zero as invalid. Version 1.0 supports only code 1 in each registry. The first TLV encodes as `01 80 01 00 00 00 01`. Digests are the 32 raw SHA-256 bytes of each complete file in file order, including any trailing data. They exclude filenames, permissions and container metadata.

## Operation requirements

Criticality governs how to handle a field that is present. Each operation separately specifies which fields must be present.

- **Compression** requires ELF inputs and emits all six fields. Use stable inputs throughout compression and extraction.
- **Extraction** requires all six fields. Check the base length and digest before reconstruction. Check the BSDIFF40 target size against the container target size. Validate the reconstructed file's size, SHA-256 and ELF magic before publishing it. A failed extraction must leave the destination untouched.
- **Target verification** requires the hash algorithm, target size and target digest. It validates the container header and compares the supplied file against those values. It does not need the base or decode the payload. It can succeed when extraction would fail.

## Payload and compatibility

Bytes [H, EOF) form a complete BSDIFF40 patch. Its 32-byte header contains the eight-byte ASCII magic `BSDIFF40`, then three eight-byte little-endian sign-magnitude integers giving compressed control length, compressed diff length and reconstructed size. These must be positive for supported ELF patches. Three bzip2 streams follow in control, diff and extra order. They must end at the declared boundaries, with the extra stream ending at EOF.

The inner format is unchanged. A standalone BSDIFF40 file is invalid as a Delta ELF container. Changes to existing field semantics or descriptor layout require a new major version. Compatible extensions use fresh field IDs. Readers must never assume H is always 136.

## Trust model

The two digests detect discrepancies relative to the supplied header. Anyone able to replace the container can also replace its digests. Version 1.0 has no signature or separate payload digest. Obtain containers from a trusted source.
