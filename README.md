# zstd.library

[Zstandard](https://facebook.github.io/zstd/) 1.6.0 as a shared library for
AmigaOS, for a 68020 or better. A sister of
[lz4.library](https://github.com/sidick/lz4.library), with the same layout.

Download it from the
[releases page](https://github.com/sidick/zstd.library/releases). All testing so
far is in emulators, [volamos](https://github.com/sidick/volamos) and Copperline:
**it has not run on a real Amiga**. `release/README.txt` says what was tested.

`zstd.library` has the 71 functions of zstd's stable API under their usual names.
It is slower and needs more memory than `lz4.library`, but packs much better. It
leaves out multithreading, the experimental functions, dictionary training and
the formats from before zstd 1.0. The library's version number is its own,
starting at 1.0; the zstd version is in the ID string. The build makes an
autodoc, `build/amiga/gen/zstd.doc`, from `library/sfd/zstd_lib.sfd` and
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
Copperline gives a third to a half of them. `docs/benchmarks.md` uses other data, so
its figures differ. Unpacking takes 94 KB.

## Building

The build uses CMake 3.21 or later and Ninja. On the host it builds and tests the portable
core:

    cmake --preset host
    cmake --build --preset host
    ctest --preset host

The preset `asan` does the same with memory checking.

The Amiga libraries need a cross compiler, GCC 16.2. `tools/crosstools` runs a command in
AmigaPorts' `amigadev/crosstools` container, which has it, and needs Docker. The container
is fixed to one build of the compiler. The XPK headers and master library are needed once,
and getting them needs `lha`:

    tools/fetch-xpk.sh
    tools/crosstools cmake --preset amiga
    tools/crosstools cmake --build --preset amiga
    ctest --preset amiga -j 8

The second command fetches
[AmigaPorts' common CMake functions](https://github.com/AmigaPorts/cmake-amiga-common-library)
into `external`. The tests run outside the container. They need the host build above and
[volamos](https://github.com/sidick/volamos) 0.28 or later. With a toolchain of your own,
leave out `tools/crosstools`, put its `bin` in `PATH`, and give the second command
`--toolchain`, with a file from
[AmigaCMakeCrossToolchains](https://github.com/AmigaPorts/AmigaCMakeCrossToolchains).

The libraries end up in `build/amiga/68020`. They run on a 68020, 68030, 68040 and 68060,
and do not open on anything older.

There is no release for the 68000: an A500 packs at 3 KB/s and unpacks at 17. The build
makes one all the same, in `build/amiga/68000`, and it passes its tests.

This makes the release archive, `build/amiga/dist/zstd_library.lha`, and tests it:

    tools/crosstools cmake --build --preset dist
    tools/crosstools cmake -G Ninja -S tests/dist -B build/dist-test
    tools/crosstools cmake --build build/dist-test
    ctest --test-dir build/dist-test -j 8

The tests include the fixed files in `tests/corpus`: good and damaged frames and
XPK files, and what packing must give.

A daily job, `tools/check_zstd.py`, opens an issue when there is a newer zstd.

## Speed

See `docs/benchmarks.md`. Every figure is from an emulator.
**Results from real machines are welcome**, the PiStorm above all: the archive has a
benchmark that is ready to run. `release/BENCH.txt` says how, and how to send the
results.

## Licence

BSD 2-Clause: see `LICENSE`. Zstandard is by Meta Platforms, Inc. and
affiliates, used here under its BSD licence; its source is in `upstream/`,
unmodified, with its own `LICENSE`.
