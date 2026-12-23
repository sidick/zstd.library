# zstd.library

[Zstandard](https://facebook.github.io/zstd/) 1.6.0 as a shared library for
classic AmigaOS. A sister of
[lz4.library](https://github.com/sidick/lz4.library), with the same layout.

**Not released yet**, and the order of its functions may still change. All testing
so far is in emulators: **it has not run on a real Amiga**.

`zstd.library` has the 71 functions of zstd's stable API under their usual names.
It is slower and needs more memory than `lz4.library`, but packs much better. It
leaves out multithreading, the experimental functions, dictionary training and
the formats from before zstd 1.0. The library's version number is its own,
starting at 1.0; the zstd version is in the ID string. The build makes an
autodoc, `build/gen/zstd.doc`, from `library/sfd/zstd_lib.sfd` and
`autodocs/zstd.txt`.

Packed data is the same, byte for byte, on every CPU, including a modern host.

## XPK

`xpkZSTD.library` is an XPK packer that uses `zstd.library`, for any program that
supports XPK. It goes in `LIBS:compressors/` and needs `zstd.library`. Its ID is
`ZSTD`. Each packed XPK chunk is one ordinary zstd frame, without zstd's own
checksum, as XPK has one. Chunks are independent of each other.

| Mode | zstd level | Space saved | Packing, KB/s | Unpacking, KB/s | Memory to pack |
|---|---:|---:|---:|---:|---:|
| 0-19 | -5 | 53.1% | 685 | 2269 | 0.5 MB |
| 20-39 | 1 | 75.2% | 482 | 1683 | 0.5 MB |
| 40-59 (default 50) | 3 | 76.5% | 331 | 1489 | 0.9 MB |
| 60-79 | 7 | 77.5% | 123 | 1440 | 1.1 MB |
| 80-94 | 9 | 77.7% | 83 | 1478 | 1.1 MB |
| 95-100 | 19 | 79.9% | 12 | 1288 | 2.8 MB |

Space saved is for the Canterbury corpus in 128 KB chunks. The speeds are
estimates for a 50 MHz 68060, from an emulator with a real card's memory times;
Copperline gives a third to a half of them. Unpacking takes 94 KB.

## Building

    tools/fetch-xpk.sh                 # once: the XPK headers and master library
    make test                          # the portable core, on the host
    make asan                          # the same with memory checking
    tools/amiga-make test              # 68000 build and tests, in a container
    tools/amiga-make CPU=68020 test    # 68020 and up

The Amiga build needs Docker, and `fetch-xpk.sh` needs `lha`. The libraries end up in `build/amiga-68000` and
`build/amiga-68020`. The 68020 one does not open on anything older.

    tools/amiga-make test-dist         # build/dist/zstd_library.lha, tested

The release archive has both builds. The tests include the fixed files in
`tests/corpus`: good and damaged frames and XPK files, and what packing must give.

## Speed

See `docs/benchmarks.md`. Every figure is from an emulator.

## Licence

BSD 2-Clause: see `LICENSE`. Zstandard is by Meta Platforms, Inc. and
affiliates, used here under its BSD licence; its source is in `upstream/`,
unmodified, with its own `LICENSE`.
