zstd.library: Zstandard 1.6.0 as a shared library, with an XPK packer

What has been tested

  Everything so far has been tested in emulators, not on a real Amiga. Both
  libraries pass their tests under volamos, as a 68000, 68020, 68040 and
  68060, with the real xpkmaster.library. zstd.library has also run under
  Copperline with its AROS ROM, and on an A1200 with the Kickstart 3.2 ROM.
  They are written for Kickstart 2.0 and up, but no real Kickstart older
  than 3.2 has been tried.

Is it for your Amiga?

  Zstandard packs much better than LZ4 but takes far more work. It suits
  a 68040 or 68060, or a fast emulated CPU such as a PiStorm. A slower Amiga
  can use it too, best for unpacking. For speed, see lz4.library.

  The library itself takes about 0.6 MB of memory, and packing takes 0.5 MB
  or more on top. The autodoc says how much for each level.

Installing

  Choose the directory for your CPU:

    Libs-68000   any Amiga
    Libs-68020   68020, 68030, 68040 and 68060: faster

  Copy zstd.library from it to LIBS:
  If you use XPK, copy compressors/xpkZSTD.library to LIBS:compressors/

  Both builds do the same and make the same packed data. The 68020 build does
  not open on a 68000 or 68010. "Version zstd.library FULL" shows which build
  it is.

  xpkZSTD.library needs zstd.library, and XPK's xpkmaster.library, which is
  not in this archive.

Using it from XPK

  The packer is called ZSTD. Higher modes pack smaller and slower; unpacking
  is quick for all of them.

    Mode    zstd level              Memory for packing
    0-19    -5                      0.5 MB
    20-39   1                       0.5 MB
    40-59   3 (the default is 50)   0.9 MB
    60-79   7                       1.1 MB
    80-94   9                       1.1 MB
    95-100  19                      2.8 MB

  Unpacking needs 94 KB. XPK's own buffers come on top. If there is not enough
  memory for packing, XPK reports that, or packs at a lower level if the
  program allows that.

  Modes 95 to 100 are very slow: about 12 KB a second on a 50 MHz 68060. They
  are for files that are packed once and unpacked often.

  The speeds XPK programs show for these modes are estimates for a 50 MHz
  68060 from an emulator. Take them as a guide to how the modes compare.

Writing programs

  Put Developer/include on the compiler's include path and include
  <proto/zstd.h>. Define struct Library *ZSTDBase and open the library with
  OpenLibrary("zstd.library", 1). The functions are zstd's own stable API;
  Developer/autodocs/zstd.doc describes them. The headers are tested with gcc,
  in C and C++.

  Three functions take or return a 64-bit number, the size of unpacked data,
  in two data registers. The autodoc's section "64-bit-numbers" explains this,
  for C and for assembler.

  Docs/benchmarks.md has speeds for several CPUs, all from emulators, and says
  how far to trust them.

Licence

  BSD 2-Clause for the library and the packer: LICENSE. BSD 3-Clause for
  Zstandard: LICENSE-ZSTD.
