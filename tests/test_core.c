/* The codec without AmigaOS: round trips, damaged input, failing allocations.
 * For the host: it needs about 10 MB. test_library.c is for the Amiga. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zstdhooks.h"
#include "zstd.h"
#include "zstd_errors.h"

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

/* What the rest of a test cannot do without. */
#define NEED(c) do { if (!(c)) { \
    printf("STOPPED line %d: %s\n", __LINE__, #c); exit(2); } } while (0)

static unsigned rng = 12345;
static unsigned next(void) { rng = rng * 1664525u + 1013904223u; return (rng & 0xFFFFFFFFu) >> 8; }

/* 0: zeros, 1: noise, 2: text with some noise */
static void make(unsigned char *b, size_t n, int kind)
{
    static const char *const words[] = { "amiga ", "copper ", "blitter ", "exec ",
        "library ", "chip ram ", "guru ", "workbench " };
    size_t i = 0;
    while (i < n) {
        const char *w = words[next() & 7];
        if (kind == 0) b[i++] = 0;
        else if (kind == 1 || (next() & 15) == 0) b[i++] = (unsigned char)next();
        else while (*w && i < n) b[i++] = (unsigned char)*w++;
    }
}

static int allocs_left = -1, live;
static void *test_alloc(size_t s)
{
    void *p;
    if (allocs_left == 0) return NULL;
    if (allocs_left > 0) allocs_left--;
    p = malloc(s);
    if (p) { memset(p, 0xA5, s); live++; }
    return p;
}
static void test_release(void *p) { live--; free(p); }

static void roundtrip(size_t n, int kind, int level)
{
    size_t cap = ZSTD_compressBound(n), c, d;
    unsigned char *src = malloc(n + 1), *cmp = malloc(cap), *out = malloc(n + 1);
    NEED(src && cmp && out);
    make(src, n, kind);
    c = ZSTD_compress(cmp, cap, src, n, level);
    NEED(!ZSTD_isError(c));
    CHECK(ZSTD_getFrameContentSize(cmp, c) == n);
    d = ZSTD_decompress(out, n, cmp, c);
    CHECK(d == n && !memcmp(src, out, n));
    if (n) CHECK(ZSTD_getErrorCode(ZSTD_decompress(out, n - 1, cmp, c)) == ZSTD_error_dstSize_tooSmall);
    free(src); free(cmp); free(out);
}

#define N 100000
static unsigned char src[N], cmp[N + 1000], bad[N + 1000], out[N];

/* A frame with a checksum, made in small steps; its size or 0. */
static size_t pack_stream(int level)
{
    ZSTD_CCtx *c = ZSTD_createCCtx();
    ZSTD_inBuffer in = { src, 0, 0 };
    ZSTD_outBuffer o = { cmp, 0, 0 };
    size_t r = 1;
    if (!c) return 0;
    ZSTD_CCtx_setParameter(c, ZSTD_c_compressionLevel, level);
    ZSTD_CCtx_setParameter(c, ZSTD_c_checksumFlag, 1);
    ZSTD_CCtx_setPledgedSrcSize(c, N);    /* or it prepares for any size: megabytes */
    while (r != 0) {
        if (in.size < N) in.size += in.size + 7001 > N ? N - in.size : 7001;
        if (o.size < sizeof cmp) o.size += o.size + 500 > sizeof cmp ? sizeof cmp - o.size : 500;
        r = ZSTD_compressStream2(c, &o, &in, in.size == N ? ZSTD_e_end : ZSTD_e_continue);
        if (ZSTD_isError(r)) { o.pos = 0; break; }
        if (in.size < N) r = 1;
    }
    ZSTD_freeCCtx(c);
    return o.pos;
}

/* The unpacked size, or -1 for an error or a frame that is not complete. */
static long unpack_stream(const void *p, size_t n, size_t step)
{
    ZSTD_DCtx *d = ZSTD_createDCtx();
    ZSTD_inBuffer in = { p, 0, 0 };
    ZSTD_outBuffer o = { out, sizeof out, 0 };
    size_t r = 1, before;
    if (!d) return -1;
    while (r != 0) {
        in.size = n - in.size < step ? n : in.size + step;
        before = in.pos + o.pos;
        r = ZSTD_decompressStream(d, &o, &in);
        if (ZSTD_isError(r) || (in.size == n && before == in.pos + o.pos)) break;
    }
    ZSTD_freeDCtx(d);
    return r == 0 ? (long)o.pos : -1;
}

static void streams(void)
{
    static const int levels[] = { -5, 1, 3, 9 };
    size_t i, c = 0;
    make(src, N, 2);
    for (i = 0; i < sizeof levels / sizeof *levels; i++) {
        c = pack_stream(levels[i]);
        NEED(c > 0 && c < N);
        CHECK(unpack_stream(cmp, c, 777) == N && !memcmp(src, out, N));
    }
    for (i = 0; i < c; i += 1 + c / 300) CHECK(unpack_stream(cmp, i, 4096) == -1);
    for (i = 0; i < 2000; i++) {          /* the checksum catches what else gets through */
        memcpy(bad, cmp, c);
        bad[6 + next() % (c - 6)] ^= (unsigned char)(1 + next() % 255);
        CHECK(unpack_stream(bad, c, 4096) != N || !memcmp(src, out, N));
    }
}

static void dictionary(void)
{
    ZSTD_CCtx *c = ZSTD_createCCtx();
    ZSTD_DCtx *d = ZSTD_createDCtx();
    ZSTD_CDict *cd = ZSTD_createCDict(src, 8000, 3);
    ZSTD_DDict *dd = ZSTD_createDDict(src, 8000);
    size_t plain, n;
    NEED(c && d && cd && dd);
    plain = ZSTD_compress(cmp, sizeof cmp, src + 8000, 1000, 3);
    n = ZSTD_compress_usingCDict(c, cmp, sizeof cmp, src + 8000, 1000, cd);
    NEED(!ZSTD_isError(n) && n < plain);
    CHECK(ZSTD_decompress_usingDDict(d, out, N, cmp, n, dd) == 1000 && !memcmp(out, src + 8000, 1000));
    CHECK(ZSTD_isError(ZSTD_decompress(out, N, cmp, n)) || memcmp(out, src + 8000, 1000));
    ZSTD_freeCCtx(c); ZSTD_freeDCtx(d); ZSTD_freeCDict(cd); ZSTD_freeDDict(dd);
}

static void failing_allocations(void)
{
    static const int levels[] = { 1, 3, 9, 19 };
    size_t i, c;
    int n;
    for (i = 0; i < sizeof levels / sizeof *levels; i++) {
        for (n = 0; n < 100; n++) {
            allocs_left = n;
            c = ZSTD_compress(cmp, sizeof cmp, src, N, levels[i]);
            CHECK(live == 0);
            if (!ZSTD_isError(c)) break;
            CHECK(ZSTD_getErrorCode(c) == ZSTD_error_memory_allocation);
        }
        NEED(n > 0 && n < 100);
        for (n = 0; n < 100; n++) {
            size_t d;
            allocs_left = n;
            d = ZSTD_decompress(out, N, cmp, c);
            CHECK(live == 0);
            if (d == N) break;
            CHECK(ZSTD_getErrorCode(d) == ZSTD_error_memory_allocation);
        }
        NEED(n > 0 && n < 100);
        for (n = 0; n < 100; n++) {
            allocs_left = n;
            c = pack_stream(levels[i]);
            CHECK(live == 0);
            if (c) break;
        }
        NEED(n > 0 && n < 100);
        for (n = 0; n < 100; n++) {
            long d;
            allocs_left = n;
            d = unpack_stream(cmp, c, 4096);
            CHECK(live == 0);
            if (d == N) break;
        }
        NEED(n > 0 && n < 100);
        allocs_left = -1;
    }
}

int main(void)
{
    static const size_t sizes[] = { 0, 1, 11, 255, 256, 4096, 65536, 131072, 131073, 300000 };
    static const int levels[] = { -5, 1, 2, 3, 5, 7, 12, 16, 19 };
    static const zstdc_allocator a = { test_alloc, test_release };
    size_t i, l;
    int k;
    zstdc_set_allocator(&a);
    CHECK(ZSTD_versionNumber() == ZSTD_VERSION_NUMBER);
    for (i = 0; i < sizeof sizes / sizeof *sizes; i++)
        for (k = 0; k < 3; k++)
            for (l = 0; l < sizeof levels / sizeof *levels; l++) roundtrip(sizes[i], k, levels[l]);
    streams();
    dictionary();
    failing_allocations();
    CHECK(live == 0);
    printf("core: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
