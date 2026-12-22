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
starting at 1.0; the zstd version is in the ID string.

## Building

    make test                          # the portable core, on the host
    make asan                          # the same with memory checking
    tools/amiga-make test              # 68000 build and tests, in a container
    tools/amiga-make CPU=68020 test    # 68020 and up

The Amiga build needs Docker. The libraries end up in `build/amiga-68000` and
`build/amiga-68020`. The 68020 one does not open on anything older.

## Licence

BSD 2-Clause: see `LICENSE`. Zstandard is by Meta Platforms, Inc. and
affiliates, used here under its BSD licence; its source is in `upstream/`,
unmodified, with its own `LICENSE`.
