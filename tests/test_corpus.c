/* Runs the fixed files in corpus/ through the codec.
 * Built for the Amiga against zstd.library and XPK, and for the host against the
 * same zstd sources directly (XPK lines are skipped there).
 *   test_corpus DIR                         DIR is this directory, with ":" or "/"
 *   test_corpus DIR golden                  print the "pack" lines
 *   test_corpus DIR xpk MODE CHUNK IN OUT   write an XPK file
 * corpus/README.md describes the manifests. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __amigaos__
#include <exec/memory.h>
#include <proto/exec.h>
#include <proto/zstd.h>
#include <xpk/xpk.h>
#include <proto/xpkmaster.h>
struct Library *ZSTDBase, *XpkBase;
/* Exact sizes, so that volamos --sanitize sees every byte out of bounds. */
#define ALLOC(n)   AllocMem((n) ? (n) : 1, MEMF_PUBLIC)
#define FREE(p, n) FreeMem(p, (n) ? (n) : 1)
#else
#include "zstd.h"
#define ALLOC(n)   malloc((n) ? (n) : 1)
#define FREE(p, n) free(p)
#endif
#include "zstd_errors.h"

typedef struct { char *p; unsigned long n; } buf;

static const char *dir;
static int checks, failures, skipped;

static void check(int ok, const char *what, const char *file, long got)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s %s: %ld\n", what, file, got); }
}

static unsigned long crc32(const char *p, unsigned long n)
{
    static unsigned long table[256];
    unsigned long c, i, k;
    if (!table[1])
        for (i = 0; i < 256; i++) {
            for (c = i, k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320UL ^ c >> 1 : c >> 1;
            table[i] = c;
        }
    for (c = 0xFFFFFFFFUL; n--; ) c = table[(c ^ (unsigned char)*p++) & 255] ^ c >> 8;
    return ~c & 0xFFFFFFFFUL;
}

static buf get(unsigned long n)
{
    buf b;
    b.n = n;
    b.p = ALLOC(n);
    if (!b.p) { printf("not enough memory for %lu bytes\n", n); exit(20); }
    memset(b.p, 0x55, n);
    return b;
}
static void drop(buf b) { FREE(b.p, b.n); }

static FILE *open_in_dir(const char *name, const char *mode)
{
    char path[200];
    FILE *f;
    snprintf(path, sizeof path, "%s%s", dir, name);
    f = fopen(path, mode);
    if (!f) { printf("cannot open %s\n", path); exit(20); }
    return f;
}

static buf load(const char *name)
{
    FILE *f = open_in_dir(name, "rb");
    buf b;
    long n;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    rewind(f);
    b = get(n);
    if (n && fread(b.p, 1, n, f) != (size_t)n) { printf("cannot read %s\n", name); exit(20); }
    fclose(f);
    return b;
}

/* The decoders: the size, or minus the error code. */
static long result(size_t n) { return ZSTD_isError(n) ? -(long)ZSTD_getErrorCode(n) : (long)n; }

static long unframe(buf in, buf out) { return result(ZSTD_decompress(out.p, out.n, in.p, in.n)); }

/* All frames in the file, taking "step" bytes at a time. */
static long unframe_by(buf in, buf out, unsigned long step)
{
    ZSTD_DStream *d = ZSTD_createDStream();
    ZSTD_inBuffer i = { NULL, 0, 0 };
    ZSTD_outBuffer o = { NULL, 0, 0 };
    size_t hint = 0, before;
    i.src = in.p;
    o.dst = out.p;
    o.size = out.n;
    if (!d) return -ZSTD_error_memory_allocation;
    while (i.pos < in.n) {
        i.size = step < in.n - i.pos ? i.pos + step : in.n;
        before = i.pos + o.pos;
        hint = ZSTD_decompressStream(d, &o, &i);
        if (ZSTD_isError(hint)) break;
        if (before == i.pos + o.pos) { hint = 1; break; }     /* no room */
    }
    ZSTD_freeDStream(d);
    if (ZSTD_isError(hint)) return result(hint);
    return hint ? -ZSTD_error_srcSize_wrong : (long)o.pos;
}
static long unframe_steps(buf in, buf out) { return unframe_by(in, out, 777); }
static long unframe_bytes(buf in, buf out) { return unframe_by(in, out, 1); }

static buf dict;
static long undict(buf in, buf out)
{
    ZSTD_DCtx *d = ZSTD_createDCtx();
    long n = -ZSTD_error_memory_allocation;
    if (d) n = result(ZSTD_decompress_usingDict(d, out.p, out.n, in.p, in.n, dict.p, dict.n));
    ZSTD_freeDCtx(d);
    return n;
}

#ifdef __amigaos__
static long unxpk_err;
static long unxpk(buf in, buf out)
{
    buf work = get(out.n + XPK_MARGIN);
    ULONG len = 0;
    unxpk_err = XpkUnpackTags(XPK_InBuf, (ULONG)in.p, XPK_InLen, in.n, XPK_OutBuf, (ULONG)work.p,
                              XPK_OutBufLen, work.n, XPK_GetOutLen, (ULONG)&len, TAG_DONE);
    if (unxpk_err == XPKERR_OK && len <= out.n) memcpy(out.p, work.p, len);
    drop(work);
    return unxpk_err == XPKERR_OK ? (long)len : unxpk_err;
}

static long pack_xpk(buf in, buf out, ULONG mode, ULONG chunk)
{
    ULONG len = 0;
    LONG err = XpkPackTags(XPK_InBuf, (ULONG)in.p, XPK_InLen, in.n, XPK_OutBuf, (ULONG)out.p,
                           XPK_OutBufLen, out.n, XPK_GetOutLen, (ULONG)&len,
                           XPK_PackMethod, (ULONG)"ZSTD", XPK_PackMode, mode,
                           chunk ? XPK_ChunkSize : XPK_Ignore, chunk, TAG_DONE);
    return err == XPKERR_OK ? (long)len : err;
}

#endif

/* "level3", "stream3", "dict3", "xpk50": pack with those settings. */
static long pack_as(const char *set, buf in, buf out)
{
    int level = atoi(set + strcspn(set, "-0123456789"));
    ZSTD_CCtx *c;
    long n = -ZSTD_error_memory_allocation;
    if (!strncmp(set, "level", 5)) return result(ZSTD_compress(out.p, out.n, in.p, in.n, level));
#ifdef __amigaos__
    if (!strncmp(set, "xpk", 3)) return pack_xpk(in, out, level, 0);
#endif
    c = ZSTD_createCCtx();
    if (!c) return n;
    if (!strncmp(set, "dict", 4)) {
        n = result(ZSTD_compress_usingDict(c, out.p, out.n, in.p, in.n, dict.p, dict.n, level));
    } else if (!strncmp(set, "stream", 6)) {      /* the size is not known, 5000 bytes at a time */
        ZSTD_outBuffer o = { NULL, 0, 0 };
        ZSTD_inBuffer i = { NULL, 0, 0 };
        o.dst = out.p;
        o.size = out.n;
        i.src = in.p;
        ZSTD_CCtx_setParameter(c, ZSTD_c_compressionLevel, level);
        ZSTD_CCtx_setParameter(c, ZSTD_c_windowLog, 16);
        ZSTD_CCtx_setParameter(c, ZSTD_c_checksumFlag, 1);
        do {
            i.size = in.n - i.pos > 5000 ? i.pos + 5000 : in.n;
            n = result(ZSTD_compressStream2(c, &o, &i, ZSTD_e_continue));
        } while (n >= 0 && i.pos < in.n);
        if (n >= 0) n = result(ZSTD_compressStream2(c, &o, &i, ZSTD_e_end));
        if (n >= 0) n = n ? -ZSTD_error_dstSize_tooSmall : (long)o.pos;
    }
    ZSTD_freeCCtx(c);
    return n;
}

static void golden(const char *plain)
{
    static const char *const sets[] = { "level-5", "level1", "level3", "level7", "level9",
                                        "level19", "stream3", "dict3", "xpk50" };
    buf in = load(plain), out = get(in.n + in.n / 16 + 2048);
    unsigned i;
    for (i = 0; i < sizeof sets / sizeof *sets; i++) {
        long n;
        if (!in.n && !strncmp(sets[i], "xpk", 3)) continue;   /* XPK refuses empty input */
        n = pack_as(sets[i], in, out);
        if (n <= 0) { printf("cannot pack %s with %s: %ld\n", plain, sets[i], n); exit(20); }
        printf("pack %s %s %ld %08lx\n", plain, sets[i], n, crc32(out.p, n));
    }
    drop(in);
    drop(out);
}

static void good(const char *kind, const char *file, const char *plain, long (*decode)(buf, buf))
{
    buf in = load(file), want = load(plain), out = get(want.n);
    long n = decode(in, out);
    check(n == (long)want.n && !memcmp(out.p, want.p, want.n), kind, file, n);
    if (decode == unframe) {
        if (want.n) {                                  /* one byte too little room */
            buf small = get(want.n - 1);
            n = decode(in, small);
            check(n == -ZSTD_error_dstSize_tooSmall, "frame, output too small:", file, n);
            drop(small);
        }
        if (in.n <= 600) {                             /* every shorter length */
            unsigned long cut;
            for (cut = 0; cut < in.n; cut++) {
                buf part = get(cut);
                memcpy(part.p, in.p, cut);
                n = decode(part, out);
                /* A cut between two frames leaves whole ones. */
                check(n < (long)want.n || !want.n, "frame, cut short:", file, n);
                drop(part);
            }
        }
    }
    drop(in);
    drop(want);
    drop(out);
}

/* "error" is the exact code, or 0 for any. */
static void bad(const char *kind, const char *file, unsigned long room, unsigned long error,
                long (*decode)(buf, buf))
{
    buf in = load(file), out = get(room);
    long n = decode(in, out);
    check(error ? n == -(long)error : n < 0, kind, file, n);
    drop(in);
    drop(out);
}

static void run(const char *line, int print)
{
    char kind[16], a[64], b[64];
    unsigned long n = 0, crc = 0;
    int got;
    if (sscanf(line, "%15s %63s %63s %lu %lx", kind, a, b, &n, &crc) < 3) {
        printf("bad line: %s", line);
        exit(20);
    }
    if (!strcmp(kind, "plain")) {
        got = sscanf(line, "%*s %*s %lu %lx", &n, &crc);
        if (!print) {
            buf p = load(a);
            check(got == 2 && p.n == n && crc32(p.p, p.n) == crc, kind, a, p.n);
            drop(p);
        }
        else golden(a);
    } else if (!strcmp(kind, "dict")) {               /* for the lines that follow */
        if (dict.p) drop(dict);
        dict = load(a);
        check(ZSTD_getDictID_fromDict(dict.p, dict.n) == strtoul(b, NULL, 10), kind, a, dict.n);
    } else if (print) {
        return;
    } else if (!strcmp(kind, "frame")) {
        good(kind, a, b, unframe);
        good("frame in steps", a, b, unframe_steps);
        good("frame in bytes", a, b, unframe_bytes);
    } else if (!strcmp(kind, "dictframe")) {
        good(kind, a, b, undict);
    } else if (!strcmp(kind, "badframe")) {
        bad(kind, a, strtoul(b, NULL, 10), n, unframe);
        bad("badframe in steps", a, strtoul(b, NULL, 10), 0, unframe_steps);
    } else if (!strcmp(kind, "badstream")) {          /* only bad as a stream */
        buf in = load(a), out = get(strtoul(b, NULL, 10));
        long len = unframe(in, out);
        check(len >= 0, "badstream in one call", a, len);
        drop(in);
        drop(out);
        bad(kind, a, strtoul(b, NULL, 10), n, unframe_steps);
    } else if (!strcmp(kind, "pack")) {               /* the same bytes on every machine */
        buf in, out;
#ifndef __amigaos__
        if (!strncmp(b, "xpk", 3)) { skipped++; return; }
#endif
        in = load(a);
        out = get(in.n + in.n / 16 + 2048);
        {
            long len = pack_as(b, in, out);
            check(len == (long)n && crc32(out.p, len) == crc, b, a, len);
        }
        drop(in);
        drop(out);
#ifdef __amigaos__
    } else if (!strcmp(kind, "xpk")) {
        good(kind, a, b, unxpk);
    } else if (!strcmp(kind, "badxpk")) {             /* the exact XPK error */
        buf in = load(a), out = get(strtoul(b, NULL, 10));
        unxpk(in, out);
        check(unxpk_err == -(long)n, kind, a, unxpk_err);
        drop(in);
        drop(out);
#else
    } else if (!strcmp(kind, "xpk") || !strcmp(kind, "badxpk")) {
        skipped++;
#endif
    } else {
        printf("bad line: %s", line);
        exit(20);
    }
}

static void run_file(const char *name, int print)
{
    char line[200];
    FILE *f = open_in_dir(name, "r");
    while (fgets(line, sizeof line, f))
        if (*line == '<') { line[strcspn(line, "\r\n")] = 0; run_file(line + 1, print); }
        else if (*line != '#' && *line != '\n' && *line != '\r') run(line, print);
    fclose(f);
}

int main(int argc, char **argv)
{
    if (argc < 2) { printf("usage: test_corpus DIR\n"); return 20; }
    dir = argv[1];
#ifdef __amigaos__
    ZSTDBase = OpenLibrary((CONST_STRPTR)"zstd.library", 1);
    XpkBase = OpenLibrary((CONST_STRPTR)XPKNAME, 0);
    if (!ZSTDBase || !XpkBase) {
        printf("cannot open the libraries\n");
        if (ZSTDBase) CloseLibrary(ZSTDBase);
        if (XpkBase) CloseLibrary(XpkBase);
        return 20;
    }
    if (argc == 7 && !strcmp(argv[2], "xpk")) {
        buf in = load(argv[5]), out = get(in.n * 2 + 1024);
        long n = pack_xpk(in, out, atoi(argv[3]), atoi(argv[4]));
        FILE *f = open_in_dir(argv[6], "wb");
        if (n <= 0 || fwrite(out.p, 1, n, f) != (size_t)n) { printf("failed: %ld\n", n); failures++; }
        fclose(f);
        drop(in);
        drop(out);
    } else
#endif
    {
        int print = argc > 2 && !strcmp(argv[2], "golden");
        run_file("corpus/manifest.txt", print);
        if (!print)
            printf("corpus: %d checks, %d failures, %d lines skipped\n", checks, failures, skipped);
        if (!print && !checks) failures++;
    }
    if (dict.p) drop(dict);
#ifdef __amigaos__
    CloseLibrary(XpkBase);
    CloseLibrary(ZSTDBase);
#endif
    return failures ? 10 : 0;
}
