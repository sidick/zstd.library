# zstd.library

[Zstandard](https://facebook.github.io/zstd/) 1.6.0 as a shared library for
classic AmigaOS. A sister of
[lz4.library](https://github.com/sidick/lz4.library), with the same layout.

**Not usable yet.** So far there is only the portable core: upstream's code,
unmodified, with its memory going through hooks, and tests that run on the host.

## Building

    make test      # the portable core, on the host
    make asan      # the same with memory checking

## Licence

BSD 2-Clause: see `LICENSE`. Zstandard is by Meta Platforms, Inc. and
affiliates, used here under its BSD licence; its source is in `upstream/`,
unmodified, with its own `LICENSE`.
