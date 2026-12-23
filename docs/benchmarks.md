# Benchmarks

`zstd.library` 1.0 (zstd 1.6.0) on emulated Amigas, December 2026. **Nothing
here has been measured on a real Amiga yet.**

Speeds are in KB/s of unpacked data. The data is the start, up to 128 KB, of
each file of the Canterbury corpus. The columns are the zstd levels of the six XPK
modes; "Unpack" is for data packed at level 3 (the others differ little, except
that level -5 unpacks about 1.5 times as fast).

## Copperline

| Machine | Build | -5 | 1 | 3 | 7 | 9 | 19 | Unpack |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| A1200, 68EC020 14 MHz, 8 MB fast | 68000 | 22 | 16 | 12 | 5.8 | 4.0 | 0.5 | 57 |
| | 68020 | 30 | 22 | 17 | 6.6 | 4.8 | 0.6 | 65 |
| A3000, 68030 25 MHz, 16 MB fast | 68000 | 40 | 29 | 21 | 10 | 7.1 | 0.9 | 103 |
| | 68020 | 52 | 38 | 28 | 12 | 8.6 | 1.1 | 120 |
| A4000, 68040 25 MHz, 16 MB fast | 68000 | 128 | 84 | 50 | 29 | 19 | 2.3 | 276 |
| | 68020 | 179 | 130 | 66 | 34 | 25 | 3.4 | 377 |
| A4000, 68060 50 MHz, 16 MB fast | 68000 | 211 | 129 | 100 | 44 | 31 | 3.6 | 353 |
| | 68020 | 294 | 221 | 147 | 50 | 38 | 5.5 | 512 |
| Space saved | | 47.3% | 68.3% | 70.4% | 71.7% | 72.0% | 74.2% | |

An A500 and an A1200 with only chip RAM are not in the table yet: level 19 takes
hours there.

## volamos, with the memory times of real cards

| Machine | Build | -5 | 1 | 3 | 7 | 9 | 19 | Unpack |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 68040 25 MHz, A3640 | 68000 | 115 | 81 | 59 | 29 | 19 | 2.4 | 334 |
| | 68020 | 142 | 100 | 76 | 31 | 20 | 3.3 | 392 |
| 68060 50 MHz, BFG9060 | 68000 | 492 | 340 | 240 | 100 | 67 | 9.0 | 1234 |
| | 68020 | 685 | 482 | 331 | 123 | 83 | 12 | 1490 |

## Against LZ4

On the same data, `lz4.library`'s best mode saves 62.5%, less than zstd's level 1.
For the A4000 with a 68040 above (68020 build), LZ4 packs at 28 KB/s in that mode
and unpacks at 1334 KB/s. zstd at level 1 packs at 130 KB/s and unpacks at
430 KB/s. So zstd is the better choice for size, and LZ4 for unpacking speed and
low memory use.

## Memory

Level 19 needs 2.8 MB for a 128 KB chunk, in one piece, besides the 0.6 MB library
and the data. It did not fit in an A3000 or A4000 with 4 MB of fast RAM; all lower
levels did. `README.txt` in the archive lists what each XPK mode needs.

## How far to trust them

- **68000 and 68020:** Copperline's timing for these is checked against test
  vectors and a real A1200, so they should be the closest.
- **68030:** Copperline uses the 68020's tables and is close to a real 25 MHz
  board in its own tests.
- **68040:** the two emulators are within a factor of 1.3 of each other.
- **68060:** volamos is 2.2 to 3.5 times faster than Copperline. They model
  caches and memory differently, which may be why. Only a real 68060 can settle
  it.

The CPU's caches are on in every run, as they are after `SetPatch`. The emulated
machines run Copperline's own AROS ROM.

## Running them

    tools/amiga-make CPU=68000 all
    tools/amiga-make CPU=68020 all
    tools/bench.py

This takes hours; name some machines (`tools/bench.py 040 060`) to run only those.

On a real Amiga, put `bench`, `bench.dat` and `zstd.library` from one of the
directories in `build/bench` together and run `bench`. It needs Kickstart 2.0
and about 4 MB of free memory for every level; with less, it leaves out those that
do not fit. On a 68040 or 68060, run it after `SetPatch`: it also reports whether
`68040.library` or `68060.library` is loaded and whether the data cache is in
copyback mode, which the speeds depend on.
