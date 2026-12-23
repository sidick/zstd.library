# Benchmarks

`zstd.library` 1.0 (zstd 1.6.0) on emulated Amigas, December 2026.

Speeds are in KB/s of unpacked data. The data is `tests/bench.dat`: two chunks of
128 KB, one of text and C source and one of 68k program code. The columns are the
zstd levels of the six XPK modes; "Unpack" is for data packed at level 3 (the
others differ little, except that level -5 unpacks about 1.5 to 2 times as fast).

## Real machines

**None yet. Yours could be the first**, and a PiStorm would be especially useful:
no emulator can tell how fast that is. The release archive has the benchmark
ready to run, in `Bench`. `BENCH.txt` there (`release/BENCH.txt` in the source)
says how, and how to send the results. It takes a few minutes.

## Copperline

| Machine | -5 | 1 | 3 | 7 | 9 | 19 | Unpack |
|---|---:|---:|---:|---:|---:|---:|---:|
| A1200, 68EC020 14 MHz, chip RAM only * | 25 | 16 | - | - | - | - | 53 |
| A1200, 68EC020 14 MHz, 8 MB fast | 36 | 23 | 16 | 7.4 | 5.6 | 0.6 | 73 |
| A3000, 68030 25 MHz, 16 MB fast | 62 | 40 | 27 | 13 | 10 | 1.0 | 136 |
| A4000, 68040 25 MHz, 16 MB fast | 214 | 137 | 70 | 37 | 29 | 3.1 | 431 |
| A4000, 68060 50 MHz, 16 MB fast | 358 | 240 | 142 | 54 | 44 | 5.1 | 580 |
| Space saved | 44.7% | 59.3% | 61.6% | 64.0% | 64.3% | 66.4% | |

\* With the Kickstart 3.2 ROM. There was not enough free memory for level 3 and up,
and "Unpack" is for level 1. The other machines run Copperline's AROS ROM.

## volamos, with the memory times of real cards

| Machine | -5 | 1 | 3 | 7 | 9 | 19 | Unpack |
|---|---:|---:|---:|---:|---:|---:|---:|
| 68040 25 MHz, A3640 | 165 | 101 | 70 | 36 | 25 | 2.9 | 434 |
| 68060 50 MHz, BFG9060 | 804 | 498 | 318 | 141 | 101 | 11 | 1675 |

## Against LZ4

On the same data and the A4000 with a 68040 above, `lz4.library`'s best mode saves
57.0%, packs at 36 KB/s and unpacks at 1672 KB/s. zstd at level 1 saves
59.3%, packs at 137 KB/s and unpacks at 452 KB/s. So zstd is the better choice for
size, and LZ4 for unpacking speed and low memory use.

## Memory

Level 19 needs 2.8 MB for a 128 KB chunk, in one piece, besides the 0.6 MB library
and the data. It does not fit in an A3000 or A4000 with 4 MB of fast RAM; all lower
levels do. `README.txt` in the archive lists what each XPK mode needs.

## How far to trust them

- **68020:** Copperline's timing is checked against test vectors and a real A1200,
  so this should be the closest.
- **68030:** Copperline uses the 68020's tables and is close to a real 25 MHz
  board in its own tests.
- **68040:** the two emulators are within a factor of 1.4 of each other.
- **68060:** volamos is 2.1 to 3.0 times faster than Copperline. They model caches and
  memory differently, which may be why. Only a real 68060 can settle it.

The CPU's caches are on in every run, as they are after `SetPatch`.

## Running them in the emulators

    tools/crosstools cmake --preset amiga
    tools/crosstools cmake --build --preset amiga
    tools/bench.py
