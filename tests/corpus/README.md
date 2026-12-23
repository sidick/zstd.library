# Test corpus

Fixed files for `test_corpus`, which runs them through the codec on the host and,
with `zstd.library` and XPK, on the Amiga. A later backend must give the same
results. `tools/make_corpus.py` made them and records how; don't regenerate them
without a reason.

Lines in `manifest.txt` (paths are relative to `tests/`):

| Line | Meaning |
|---|---|
| `plain FILE SIZE CRC32` | Unpacked data |
| `frame FILE PLAIN` | One or more zstd frames that decode to PLAIN |
| `dict FILE ID` | The dictionary for the lines that follow, and its number |
| `dictframe FILE PLAIN` | Frames that decode to PLAIN with that dictionary |
| `xpk FILE PLAIN` | An XPK file that unpacks to PLAIN |
| `badframe FILE ROOM [ERROR]` | Must give an error, with ROOM bytes for the output. ERROR is the `ZSTD_ErrorCode` when unpacked in one call |
| `badstream FILE ROOM ERROR` | Must give this error as a stream, and unpack in one call |
| `badxpk FILE ROOM ERROR` | Must give XPK error -ERROR |
| `pack PLAIN SETTING SIZE CRC32` | What packing PLAIN must produce, to the byte |
| `<FILE` | Read more lines from FILE |

The `pack` lines, in `packed.txt`, are from the 68000 build. zstd packs to the same
bytes on every CPU, so they hold for the 68020 build and for the host too. A
new zstd version can change them. The host skips only the XPK lines.

The good frames are from the `zstd` 1.6.0 command, and some are written by hand
from the format description. The plain data is all generated.
