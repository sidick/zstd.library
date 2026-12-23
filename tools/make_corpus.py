#!/usr/bin/env python3
"""Make the files in tests/corpus. They are committed and must
not change without a reason: this records where they came from.

usage: tools/make_corpus.py [--packed]

--packed makes only corpus/packed.txt again, for a new zstd that packs to other
bytes. The other files stay: they check that it still reads the old data.

Needs the zstd command (1.6.0 was used), volamos, and the 68000 build with its
tests (tools/amiga-make CPU=68000 all; third_party/xpk)."""
import os
import shutil
import struct
import subprocess
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TESTS = f'{ROOT}/tests'
AMIGA = f'{ROOT}/build/amiga-68000'
WORDS = ('amiga copper blitter exec library chip ram guru workbench intuition the a of and to is '
         'screen window gadget signal task message port device interrupt disk sector track boot '
         'kickstart paula denise agnus sprite bitplane palette audio sample').split()

lines = []


def put(name, data):
    with open(f'{TESTS}/{name}', 'wb') as f:
        f.write(data)


def get(name):
    with open(f'{TESTS}/{name}', 'rb') as f:
        return f.read()


class Random:
    """A fixed generator: Python's own may change."""
    def __init__(self, seed):
        self.x = seed

    def __call__(self, n):
        self.x = (self.x * 1103515245 + 12345) & 0x7FFFFFFF
        return (self.x >> 8) % n


def text(n, r):
    out = ''
    while len(out) < n:
        # The square makes some words much more common than others.
        out += WORDS[r(len(WORDS)) * r(len(WORDS)) // len(WORDS)]
        out += '.\n' if r(12) == 0 else ', ' if r(9) == 0 else ' '
    return out[:n].encode()


text_like = text


def noise(n, r):
    return bytes(r(256) for _ in range(n))


def records(n, r):
    """Like a table of structures: big-endian longs, with small steps."""
    out, address, count = b'', 0x07E00000, 0
    while len(out) < n:
        address += 4 * r(64)
        count += 1
        out += struct.pack('>IHHI', address, count & 0xFFFF, r(5), 0)
    return out[:n]


def raw(data, last=False):
    """A block, written from the format description: stored data."""
    return struct.pack('<I', last | 0 << 1 | len(data) << 3)[:3] + data


def rle(byte, n, last=False):
    """A block that repeats one byte."""
    return struct.pack('<I', last | 1 << 1 | n << 3)[:3] + bytes([byte])


MAGIC = struct.pack('<I', 0xFD2FB528)


def flip(data, at, bits=0x40):
    data = bytearray(data)
    data[at] ^= bits
    return bytes(data)


def zstd(name, *args):
    return subprocess.run(['zstd', '-q', '-c', *args, f'{TESTS}/{name}'], check=True,
                          stdin=subprocess.DEVNULL, stdout=subprocess.PIPE).stdout


def amiga(*args):
    done = subprocess.run(['volamos', '--cpu', '68000', '--libs-dir', '.', '-V', 'WORK:.',
                           '-V', f'TESTS:{TESTS}', '--cwd', 'WORK:', 'test_corpus', 'TESTS:', *args],
                          cwd=AMIGA, stdout=subprocess.PIPE)
    if done.returncode:
        raise SystemExit(f'test_corpus {args}: {done.returncode}: {done.stdout}')
    return done.stdout


def packed():
    # A library left from before the update would give the old results.
    subprocess.run([f'{ROOT}/tools/amiga-make', 'CPU=68000', 'all'], check=True)
    shutil.copy(f'{ROOT}/third_party/xpk/xpkmaster.library', AMIGA)
    put('corpus/packed.txt', b'# What the 68000 build packs: file, setting, size, CRC-32.\n' + amiga('golden'))


def plains():
    r = Random(1)
    mixed = (text(30000, r) + noise(9000, r) + bytes(20000) + records(20000, r) +
             text(30000, r))                      # over 64 KB, so matches reach their limit
    for name, data in [('empty', b''), ('one', b'A'), ('short', b'amiga amiga amiga amiga!'),
                       ('zeros', bytes(70000)), ('noise', noise(3000, r)), ('text', text(40000, r)),
                       ('mixed', mixed)]:
        put(f'corpus/{name}.bin', data)
        lines.append(f'plain corpus/{name}.bin {len(data)} {zlib.crc32(data):08x}')


def bad(kind, name, data, room, error=''):
    ext = {'badframe': 'zst', 'badstream': 'zst', 'badxpk': 'xpk'}[kind]
    put(f'corpus/bad-{name}.{ext}', data)
    lines.append(f'{kind} corpus/bad-{name}.{ext} {room} {error}'.rstrip())


def frame(name, data, plain, kind='frame'):
    put(f'corpus/{name}.zst', data)
    lines.append(f'{kind} corpus/{name}.zst corpus/{plain}.bin')
    return data


def frames():
    for plain in ('empty', 'one', 'short', 'zeros', 'noise'):
        frame(plain, zstd(f'corpus/{plain}.bin'), plain)
    for plain in ('text', 'mixed'):
        frame(f'{plain}-fast5', zstd(f'corpus/{plain}.bin', '--fast=5'), plain)
        for level in (1, 3, 9, 19):
            frame(f'{plain}-{level}', zstd(f'corpus/{plain}.bin', f'-{level}'), plain)
    frame('mixed-22', zstd('corpus/mixed.bin', '--ultra', '-22', '--no-check'), 'mixed')
    frame('mixed-long', zstd('corpus/mixed.bin', '-3', '--long=20', '--no-content-size'), 'mixed')
    frame('mixed-w10', zstd('corpus/mixed.bin', '--zstd=wlog=10,strat=5', '-5'), 'mixed')
    frame('mixed-small', zstd('corpus/mixed.bin', '-5', '--target-compressed-block-size=1340'), 'mixed')

    text = get('corpus/text.bin')
    skip = struct.pack('<II', 0x184D2A53, 11) + b'hello amiga'
    put('corpus/half1.tmp', text[:15000])
    put('corpus/half2.tmp', text[15000:])
    frame('text-frames', skip + zstd('corpus/half1.tmp', '-1') + skip + zstd('corpus/half2.tmp', '-12') + skip,
          'text')

    # By hand. The header byte: 0x20, the size gives the window; 0x40 and up, how
    # many bytes the size has. 0x58 as a window is 2 MB, 0x90 is 256 MB.
    short = get('corpus/short.bin')
    n = len(short)
    frame('hand-raw', MAGIC + bytes([0x20, n]) + raw(short, True), 'short')
    frame('hand-blocks', MAGIC + b'\0\x58' + raw(short[:5]) + raw(b'') + raw(short[5:6]) +
          raw(short[6:], True), 'short')
    frame('hand-size8', MAGIC + b'\xe0' + struct.pack('<Q', n) + raw(short, True), 'short')
    frame('hand-rle', MAGIC + b'\0\x58' + rle(0, 65535) + rle(0, 4465) + raw(b'', True), 'zeros')

    # f has a header of 7 bytes: magic, flags, 2 bytes of size (less 256).
    size = len(text)
    f = zstd('corpus/text.bin', '-9')
    assert f[:7] == MAGIC + b'\x64' + struct.pack('<H', size - 256)
    room = 2 * size
    PREFIX, FRAME, WINDOW, CORRUPT, CHECKSUM, DICT, SMALL, SOURCE = 10, 14, 16, 20, 22, 32, 70, 72
    bad('badframe', 'magic', flip(f, 0), room, PREFIX)
    bad('badframe', 'old-format', b'\x27' + f[1:], room, PREFIX)            # zstd 0.7
    bad('badframe', 'reserved-bit', flip(f, 4, 8), room, FRAME)
    bad('badframe', 'content-size', f[:5] + struct.pack('<H', size - 255) + f[7:], room, CORRUPT)
    bad('badframe', 'block-type', f[:7] + bytes([f[7] | 6]) + f[8:], room, CORRUPT)
    bad('badframe', 'block-data', flip(f, len(f) // 2), room)
    bad('badframe', 'content-check', flip(f, len(f) - 1), room, CHECKSUM)
    bad('badframe', 'cut-header', f[:6], room, SOURCE)
    bad('badframe', 'cut-block', f[:len(f) // 2], room, SOURCE)
    bad('badframe', 'cut-end', f[:-3], room)
    bad('badframe', 'more-after-end', f + b'hello amiga', room, SOURCE)
    bad('badframe', 'output-full', f, size - 1, SMALL)
    bad('badframe', 'block-too-big', MAGIC + b'\0\x00' + raw(bytes(2000), True), 4000, CORRUPT)
    bad('badframe', 'skippable-cut', skip[:-1], room, SOURCE)
    # Fine in one call, but a stream would allocate 256 MB: the limit is 128.
    bad('badstream', 'window-huge', MAGIC + b'\0\x90' + raw(short, True), 100, WINDOW)

    # A dictionary from samples of the text, and one of plain data.
    r = Random(3)
    samples = []
    for i in range(300):
        put(f'corpus/{i}.tmp', text_like(200 + r(600), r))
        samples.append(f'{TESTS}/corpus/{i}.tmp')
    subprocess.run(['zstd', '-q', '-f', '--train', *samples, '--maxdict=4096', '--dictID=20261223',
                    '-o', f'{TESTS}/corpus/trained.dict'], check=True, stdin=subprocess.DEVNULL)
    put('corpus/plain.dict', text[:3000])
    for name, number in ('plain', 0), ('trained', 20261223):
        lines.append(f'dict corpus/{name}.dict {number}')
        for level in (1, 19):
            d = frame(f'dict-{name}-{level}',
                      zstd('corpus/text.bin', f'-{level}', '-D', f'{TESTS}/corpus/{name}.dict'),
                      'text', 'dictframe')
    bad('badframe', 'needs-dict', d, room, DICT)


def xor16(data):
    data += bytes(len(data) & 1)
    x = 0
    for i in range(0, len(data), 2):
        x ^= data[i] << 8 | data[i + 1]
    return x


def xpk():
    def pack(name, plain, mode, chunk):
        amiga('xpk', str(mode), str(chunk), f'corpus/{plain}.bin', f'corpus/{name}.xpk')
        lines.append(f'xpk corpus/{name}.xpk corpus/{plain}.bin')
        return get(f'corpus/{name}.xpk')
    pack('mixed', 'mixed', 50, 0)
    pack('mixed-chunks', 'mixed', 100, 4096)      # the noise makes stored chunks
    pack('noise', 'noise', 50, 0)
    f = pack('text', 'text', 30, 0)
    # 36 bytes of file header, then type, check, data check, packed and unpacked size.
    long = f[32] & 1
    data = 36 + (12 if long else 8)
    size = struct.unpack('>I', f[40:44])[0] if long else struct.unpack('>H', f[40:42])[0]
    assert f[36] == 1 and xor16(f[data:data + (size + 3 & ~3)]) == struct.unpack('>H', f[38:40])[0]

    def damaged(at, new):
        """Damage the zstd data and correct both checksums, so that only the
        packer can notice."""
        b = bytearray(f)
        b[at:at + len(new)] = new
        b[38:40] = struct.pack('>H', xor16(bytes(b[data:data + (size + 3 & ~3)])))
        b[37] = 0
        for x in b[36:37] + b[38:data]:
            b[37] ^= x
        return bytes(b)
    assert damaged(data, f[data:data + 1]) == f
    CHECKSUM, CORRUPT = 5, 14
    room = 40000
    bad('badxpk', 'file-header', flip(f, 12), room, CHECKSUM)
    bad('badxpk', 'chunk-header', flip(f, 41), room, CHECKSUM)
    bad('badxpk', 'data', flip(f, data + size // 2), room, CHECKSUM)
    bad('badxpk', 'frame-magic', damaged(data, b'AMIG'), room, CORRUPT)
    bad('badxpk', 'frame-size', damaged(data + 5, b'\0\0'), room, CORRUPT)
    bad('badxpk', 'block', damaged(data + size // 2, b'\xff' * 40), room, CORRUPT)


def main():
    shutil.copy(f'{ROOT}/third_party/xpk/xpkmaster.library', AMIGA)
    for name in os.listdir(f'{TESTS}/corpus'):
        if name.endswith(('.bin', '.zst', '.xpk', '.dict', '.tmp')):
            os.remove(f'{TESTS}/corpus/{name}')
    plains()
    frames()
    xpk()
    for name in os.listdir(f'{TESTS}/corpus'):
        if name.endswith('.tmp'):
            os.remove(f'{TESTS}/corpus/{name}')
    lines.insert(0, 'dict corpus/trained.dict 20261223')        # the "pack" lines use it
    put('corpus/packed.txt', b'')
    put('corpus/manifest.txt', ('# Made by tools/make_corpus.py. README.md describes the lines.\n' +
                                '\n'.join(lines) + '\n<corpus/packed.txt\n').encode())
    packed()


if sys.argv[1:] == ['--packed']:
    packed()
elif sys.argv[1:]:
    raise SystemExit('usage: tools/make_corpus.py [--packed]')
else:
    main()
