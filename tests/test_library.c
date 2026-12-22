/* Calls every zstd.library vector and checks the results. Built for the Amiga
 * against the library, and for the host against the same sources directly.
 *   test_library              run the checks
 *   test_library write FILE   write a frame of the test data
 *   test_library read FILE    decode such a frame and compare */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __amigaos__
#include <exec/execbase.h>
#include <proto/exec.h>
#include <proto/zstd.h>
#include "version.h"
struct Library *ZSTDBase;
#else
#include "zstd.h"
/* The library's own form of the two functions that return a struct. */
#define ZSTD_cParam_getBoundsA(b, p) (*(b) = ZSTD_cParam_getBounds(p))
#define ZSTD_dParam_getBoundsA(b, p) (*(b) = ZSTD_dParam_getBounds(p))
#endif
#include "zstd_errors.h"

#define N     60000
#define CAP   61000
#define DICT  8000

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
/* What the rest of a test cannot do without. */
#define NEED(c) do { CHECK(c); if (failures) return; } while (0)

static char *src, *cmp, *out;

static void make_data(void)
{
    static const char *const words[] = { "amiga ", "copper ", "blitter ", "exec ",
        "library ", "chip ram ", "guru ", "workbench " };
    unsigned r = 12345;
    int n = 0;
    while (n < N) {
        const char *w;
        r = (r * 1103515245u + 12345u) & 0x7FFFFFFFu;
        for (w = words[(r >> 16) & 7]; *w && n < N; ) src[n++] = *w++;
        if (((r >> 20) & 15) == 0 && n < N) src[n++] = (char)(r >> 8);
    }
}

/* The n bytes in out are those at p. Clears them for the next check. */
static int same(size_t got, const char *p, size_t n)
{
    int ok = got == n && !memcmp(out, p, n);
    memset(out, 0, N);
    return ok;
}

static void test_simple(void)
{
    ZSTD_FrameHeader h;
    size_t c, bound = ZSTD_compressBound(N), bad;
    static const int levels[] = { -7, 1, 3, 6, 9, 13, 19 };
    unsigned i;
    CHECK(ZSTD_versionNumber() == ZSTD_VERSION_NUMBER);
    CHECK(!strcmp(ZSTD_versionString(), ZSTD_VERSION_STRING));
    CHECK(ZSTD_minCLevel() < -1000 && ZSTD_maxCLevel() == 22 && ZSTD_defaultCLevel() == 3);
    NEED(bound > N && bound <= CAP);
    for (i = 0; i < sizeof levels / sizeof *levels; i++) {
        c = ZSTD_compress(cmp, CAP, src, N, levels[i]);
        CHECK(!ZSTD_isError(c) && c < N / 2);
        CHECK(same(ZSTD_decompress(out, N, cmp, c), src, N));
    }
    c = ZSTD_compress(cmp, CAP, src, N, 3);
    NEED(!ZSTD_isError(c));
    CHECK(ZSTD_getFrameContentSize(cmp, c) == N);
    CHECK(ZSTD_getFrameContentSize(src, c) == ZSTD_CONTENTSIZE_ERROR);
    CHECK(ZSTD_getDecompressedSize(cmp, c) == N);
    CHECK(ZSTD_findFrameCompressedSize(cmp, CAP) == c);
    CHECK(ZSTD_getFrameHeader(&h, cmp, c) == 0);
    CHECK(h.frameContentSize == N && h.windowSize == N && h.frameType == ZSTD_frame);
    CHECK(h.dictID == 0 && h.checksumFlag == 0 && h.headerSize >= 5);
    CHECK(ZSTD_getFrameHeader(&h, cmp, 3) > 3);

    bad = ZSTD_decompress(out, N - 1, cmp, c);
    CHECK(ZSTD_isError(bad) && ZSTD_getErrorCode(bad) == ZSTD_error_dstSize_tooSmall);
    CHECK(strlen(ZSTD_getErrorName(bad)) > 5 && !ZSTD_isError(c));
    CHECK(ZSTD_getErrorCode(ZSTD_compress(cmp, 100, src, N, 3)) == ZSTD_error_dstSize_tooSmall);
    c = ZSTD_compress(cmp, CAP, src, N, 3);
    CHECK(ZSTD_isError(ZSTD_decompress(out, N, cmp, c - 1)));
    cmp[0] ^= 1;
    CHECK(ZSTD_getErrorCode(ZSTD_decompress(out, N, cmp, c)) == ZSTD_error_prefix_unknown);
}

static void test_contexts(void)
{
    ZSTD_CCtx *cc = ZSTD_createCCtx();
    ZSTD_DCtx *dc = ZSTD_createDCtx();
    ZSTD_bounds b;
    size_t c, n;
    NEED(cc && dc);
    c = ZSTD_compressCCtx(cc, cmp, CAP, src, N, 5);
    CHECK(!ZSTD_isError(c) && same(ZSTD_decompressDCtx(dc, out, N, cmp, c), src, N));
    CHECK(ZSTD_sizeof_CCtx(cc) > 100000 && ZSTD_sizeof_DCtx(dc) > 50000);

    memset(&b, 0x55, sizeof b);
    ZSTD_cParam_getBoundsA(&b, ZSTD_c_windowLog);
    CHECK(b.error == 0 && b.lowerBound == 10 && b.upperBound == (sizeof(size_t) == 4 ? 30 : 31));
    b = ZSTD_cParam_getBounds(ZSTD_c_compressionLevel);
    CHECK(b.error == 0 && b.lowerBound == ZSTD_minCLevel() && b.upperBound == 22);
    memset(&b, 0x55, sizeof b);
    ZSTD_dParam_getBoundsA(&b, ZSTD_d_windowLogMax);
    CHECK(b.error == 0 && b.lowerBound == 10 && b.upperBound >= 30);
    b = ZSTD_dParam_getBounds((ZSTD_dParameter)12345);
    CHECK(ZSTD_isError(b.error));

    CHECK(ZSTD_CCtx_setParameter(cc, ZSTD_c_compressionLevel, 7) == 7);
    CHECK(ZSTD_isError(ZSTD_CCtx_setParameter(cc, ZSTD_c_windowLog, 99)));
    CHECK(!ZSTD_isError(ZSTD_CCtx_setParameter(cc, ZSTD_c_checksumFlag, 1)));
    /* This build has one thread. */
    CHECK(ZSTD_isError(ZSTD_CCtx_setParameter(cc, ZSTD_c_nbWorkers, 2)));
    c = ZSTD_compress2(cc, cmp, CAP, src, N);
    NEED(!ZSTD_isError(c));
    CHECK(same(ZSTD_decompressDCtx(dc, out, N, cmp, c), src, N));
    cmp[c - 1] ^= 1;
    n = ZSTD_decompressDCtx(dc, out, N, cmp, c);
    CHECK(ZSTD_getErrorCode(n) == ZSTD_error_checksum_wrong);
    CHECK(ZSTD_CCtx_reset(cc, ZSTD_reset_session_and_parameters) == 0);

    /* The size is 64 bits, in two registers: a wrong one must be noticed, in
     * either half. */
    CHECK(ZSTD_CCtx_setPledgedSrcSize(cc, N) == 0);
    c = ZSTD_compress2(cc, cmp, CAP, src, N);
    CHECK(!ZSTD_isError(c) && ZSTD_getFrameContentSize(cmp, c) == N);
    {
        ZSTD_inBuffer in = { src, N, 0 };
        ZSTD_outBuffer o = { cmp, CAP, 0 };
        CHECK(ZSTD_CCtx_setPledgedSrcSize(cc, 0x100000000ULL + N) == 0);
        ZSTD_CCtx_setParameter(cc, ZSTD_c_windowLog, 15);
        CHECK(!ZSTD_isError(ZSTD_compressStream2(cc, &o, &in, ZSTD_e_flush)));
        CHECK(ZSTD_getFrameContentSize(cmp, o.pos) == 0x100000000ULL + N);
        CHECK(ZSTD_getErrorCode(ZSTD_compressStream2(cc, &o, &in, ZSTD_e_end)) == ZSTD_error_srcSize_wrong);
    }

    ZSTD_CCtx_reset(cc, ZSTD_reset_session_and_parameters);
    c = ZSTD_compress2(cc, cmp, CAP, src, N);
    CHECK(!ZSTD_isError(ZSTD_DCtx_setParameter(dc, ZSTD_d_windowLogMax, 10)));
    {
        ZSTD_inBuffer in = { cmp, c, 0 };
        ZSTD_outBuffer o = { out, 100, 0 };
        n = ZSTD_decompressStream(dc, &o, &in);
        CHECK(ZSTD_getErrorCode(n) == ZSTD_error_frameParameter_windowTooLarge);
    }
    CHECK(ZSTD_DCtx_reset(dc, ZSTD_reset_session_and_parameters) == 0);
    CHECK(same(ZSTD_decompressDCtx(dc, out, N, cmp, c), src, N));
    CHECK(ZSTD_freeCCtx(cc) == 0 && ZSTD_freeDCtx(dc) == 0);
    CHECK(ZSTD_freeCCtx(NULL) == 0 && ZSTD_freeDCtx(NULL) == 0);
}

/* Unpack the frame of c bytes in cmp, in small steps. */
static long unstream(ZSTD_DStream *ds, size_t c)
{
    ZSTD_inBuffer in = { cmp, 0, 0 };
    ZSTD_outBuffer o = { out, 0, 0 };
    size_t r = 1, before;
    while (r) {
        in.size = c - in.size < 333 ? c : in.size + 333;
        o.size = N - o.size < 1000 ? N : o.size + 1000;
        before = in.pos + o.pos;
        r = ZSTD_decompressStream(ds, &o, &in);
        if (ZSTD_isError(r)) return -1;
        if (r && in.size == c && o.size == N && before == in.pos + o.pos) return -2;
    }
    return o.pos;
}

static void test_streams(void)
{
    ZSTD_CStream *cs = ZSTD_createCStream();
    ZSTD_DStream *ds = ZSTD_createDStream();
    ZSTD_outBuffer o = { cmp, CAP, 0 };
    size_t r, pos, flushed;
    NEED(cs && ds);
    CHECK(ZSTD_CStreamInSize() == 131072 && ZSTD_CStreamOutSize() > 131072);
    CHECK(ZSTD_DStreamInSize() > 131072 && ZSTD_DStreamOutSize() == 131072);

    CHECK(ZSTD_initCStream(cs, 1) == 0);
    for (pos = 0; pos < N; pos += 6000) {
        ZSTD_inBuffer in = { src + pos, 6000, 0 };
        r = ZSTD_compressStream(cs, &o, &in);
        CHECK(!ZSTD_isError(r) && in.pos == 6000);
        if (pos == 30000) {
            CHECK(ZSTD_flushStream(cs, &o) == 0);
            flushed = o.pos;
            CHECK(flushed > 1000);
        }
    }
    CHECK(ZSTD_endStream(cs, &o) == 0);
    CHECK(ZSTD_getFrameContentSize(cmp, o.pos) == ZSTD_CONTENTSIZE_UNKNOWN);
    CHECK(ZSTD_sizeof_CStream(cs) > 100000);
    CHECK(!ZSTD_isError(ZSTD_initDStream(ds)));
    CHECK(same(unstream(ds, o.pos), src, N));
    CHECK(ZSTD_sizeof_DStream(ds) > 100000);
    CHECK(unstream(ds, o.pos - 1) < 0);

    ZSTD_initCStream(cs, 6);
    ZSTD_CCtx_setPledgedSrcSize(cs, N);
    o.pos = 0;
    {
        ZSTD_inBuffer in = { src, N, 0 };
        CHECK(ZSTD_compressStream2(cs, &o, &in, ZSTD_e_end) == 0 && in.pos == N);
    }
    ZSTD_initDStream(ds);
    CHECK(same(unstream(ds, o.pos), src, N));
    CHECK(ZSTD_freeCStream(cs) == 0 && ZSTD_freeDStream(ds) == 0);
}

static void test_dictionaries(void)
{
    const char *body = src + DICT;
    const size_t len = 2000;
    ZSTD_CCtx *cc = ZSTD_createCCtx();
    ZSTD_DCtx *dc = ZSTD_createDCtx();
    ZSTD_CDict *cd = ZSTD_createCDict(src, DICT, 3);
    ZSTD_DDict *dd = ZSTD_createDDict(src, DICT), *ref = ZSTD_createDDict_byReference(src, DICT);
    static const unsigned char formatted[8] = { 0x37, 0xA4, 0x30, 0xEC, 0x78, 0x56, 0x34, 0x12 };
    size_t plain, c;
    NEED(cc && dc && cd && dd && ref);
    plain = ZSTD_compress(cmp, CAP, body, len, 3);

    c = ZSTD_compress_usingDict(cc, cmp, CAP, body, len, src, DICT, 3);
    CHECK(!ZSTD_isError(c) && c < plain);
    CHECK(same(ZSTD_decompress_usingDict(dc, out, N, cmp, c, src, DICT), body, len));
    c = ZSTD_compress_usingCDict(cc, cmp, CAP, body, len, cd);
    CHECK(!ZSTD_isError(c) && c < plain);
    CHECK(same(ZSTD_decompress_usingDDict(dc, out, N, cmp, c, dd), body, len));
    CHECK(same(ZSTD_decompress_usingDDict(dc, out, N, cmp, c, ref), body, len));
    CHECK(ZSTD_sizeof_CDict(cd) > DICT && ZSTD_sizeof_DDict(dd) > DICT);
    CHECK(ZSTD_sizeof_DDict(dd) == ZSTD_sizeof_DDict(ref) + DICT);

    CHECK(ZSTD_getDictID_fromDict(formatted, 8) == 0x12345678);
    CHECK(ZSTD_getDictID_fromDict(src, DICT) == 0);
    CHECK(ZSTD_getDictID_fromCDict(cd) == 0 && ZSTD_getDictID_fromDDict(dd) == 0);
    CHECK(ZSTD_getDictID_fromFrame(cmp, c) == 0);

    CHECK(ZSTD_CCtx_loadDictionary(cc, src, DICT) == 0 && ZSTD_DCtx_loadDictionary(dc, src, DICT) == 0);
    c = ZSTD_compress2(cc, cmp, CAP, body, len);
    CHECK(!ZSTD_isError(c) && c < plain && same(ZSTD_decompressDCtx(dc, out, N, cmp, c), body, len));

    CHECK(ZSTD_CCtx_loadDictionary_advanced(cc, src, DICT, ZSTD_dlm_byRef, ZSTD_dct_rawContent) == 0);
    CHECK(ZSTD_DCtx_loadDictionary_advanced(dc, src, DICT, ZSTD_dlm_byRef, ZSTD_dct_rawContent) == 0);
    c = ZSTD_compress2(cc, cmp, CAP, body, len);
    CHECK(!ZSTD_isError(c) && c < plain && same(ZSTD_decompressDCtx(dc, out, N, cmp, c), body, len));
    /* The last argument arrives: src is not a formatted dictionary. */
    c = ZSTD_DCtx_loadDictionary_advanced(dc, src, DICT, ZSTD_dlm_byRef, ZSTD_dct_fullDict);
    CHECK(ZSTD_getErrorCode(c) == ZSTD_error_dictionary_corrupted);

    CHECK(ZSTD_CCtx_refCDict(cc, cd) == 0 && ZSTD_DCtx_refDDict(dc, dd) == 0);
    c = ZSTD_compress2(cc, cmp, CAP, body, len);
    CHECK(!ZSTD_isError(c) && c < plain && same(ZSTD_decompressDCtx(dc, out, N, cmp, c), body, len));

    CHECK(ZSTD_CCtx_refPrefix(cc, src, DICT) == 0);
    c = ZSTD_compress2(cc, cmp, CAP, body, len);
    CHECK(ZSTD_DCtx_refPrefix(dc, src, DICT) == 0);
    CHECK(!ZSTD_isError(c) && c < plain && same(ZSTD_decompressDCtx(dc, out, N, cmp, c), body, len));

    CHECK(ZSTD_freeCDict(cd) == 0 && ZSTD_freeDDict(dd) == 0 && ZSTD_freeDDict(ref) == 0);
    ZSTD_freeCCtx(cc);
    ZSTD_freeDCtx(dc);
}

#ifdef __amigaos__
/* A caller may rely on d2-d7 and a2-a5 (a6 is the base). Load them with known
 * values around a ZSTD_compress(), and look at them after. */
static int registers_kept(void)
{
    static ULONG before[10], after[10], args[6];
    int i;
    for (i = 0; i < 10; i++) before[i] = 0x11110000UL * (i + 1) + i;
    before[0] = 1;                         /* d2: the level */
    args[0] = (ULONG)cmp;
    args[1] = (ULONG)src;
    args[2] = CAP;
    args[3] = N;
    args[4] = (ULONG)ZSTDBase;
    args[5] = (ULONG)after;
    __asm volatile (
        "movem.l d2-d7/a2-a6,-(sp)\n\t"
        "move.l %1,-(sp)\n\t"
        "move.l %0,a0\n\t"
        "movem.l (a0),d2-d7/a2-a5\n\t"
        "move.l (sp),a1\n\t"
        "move.l 16(a1),a6\n\t"
        "move.l (a1),a0\n\t"
        "move.l 8(a1),d0\n\t"
        "move.l 12(a1),d1\n\t"
        "move.l 4(a1),a1\n\t"
        "jsr -42(a6)\n\t"                  /* ZSTD_compress, the third vector */
        "move.l (sp)+,a1\n\t"
        "move.l 20(a1),a0\n\t"
        "movem.l d2-d7/a2-a5,(a0)\n\t"
        "movem.l (sp)+,d2-d7/a2-a6"
        : : "g" (before), "g" (args) : "d0", "d1", "a0", "a1", "memory", "cc");
    return !memcmp(before, after, sizeof before);
}

static void test_base(void)
{
    struct Library *again;
    CHECK(ZSTDBase->lib_Version == LIB_VERSION && ZSTDBase->lib_Revision == LIB_REVISION);
    CHECK(ZSTDBase->lib_Node.ln_Type == NT_LIBRARY);
    CHECK(!strncmp((char *)ZSTDBase->lib_IdString, "zstd.library ", 13));
    CHECK(ZSTDBase->lib_OpenCnt == 1);
    again = OpenLibrary((CONST_STRPTR)"zstd.library", LIB_VERSION);
    CHECK(again == ZSTDBase && ZSTDBase->lib_OpenCnt == 2);
    if (again) CloseLibrary(again);
    CHECK(ZSTDBase->lib_OpenCnt == 1);
    CHECK(OpenLibrary((CONST_STRPTR)"zstd.library", LIB_VERSION + 1) == NULL);
}

/* An expunge waits for the last close, then takes the library off the list. */
static void test_expunge(void)
{
    struct Node *n;
    Forbid();
    RemLibrary(ZSTDBase);
    n = FindName(&SysBase->LibList, (CONST_STRPTR)"zstd.library");
    CHECK(n == &ZSTDBase->lib_Node && (ZSTDBase->lib_Flags & LIBF_DELEXP));
    CloseLibrary(ZSTDBase);
    n = FindName(&SysBase->LibList, (CONST_STRPTR)"zstd.library");
    Permit();
    CHECK(n == NULL);
    ZSTDBase = OpenLibrary((CONST_STRPTR)"zstd.library", LIB_VERSION);
    CHECK(ZSTDBase != NULL);
}
#endif

static int file_mode(const char *mode, const char *name)
{
    FILE *f = fopen(name, *mode == 'w' ? "wb" : "rb");
    size_t c;
    int ok;
    if (!f) return 0;
    if (*mode == 'w') {
        c = ZSTD_compress(cmp, CAP, src, N, 9);
        ok = !ZSTD_isError(c) && fwrite(cmp, 1, c, f) == c;
    } else {
        c = fread(cmp, 1, CAP, f);
        ok = same(ZSTD_decompress(out, N, cmp, c), src, N);
    }
    if (fclose(f)) ok = 0;
    printf("%s %s: %s\n", mode, name, ok ? "ok" : "FAILED");
    return ok;
}

int main(int argc, char **argv)
{
    int rc = 1;
#ifdef __amigaos__
    ZSTDBase = OpenLibrary((CONST_STRPTR)"zstd.library", LIB_VERSION);
    if (!ZSTDBase) { printf("cannot open zstd.library\n"); return 20; }
#endif
    src = malloc(N);
    cmp = malloc(CAP);
    out = malloc(N);
    if (src && cmp && out) {
        make_data();
        if (argc == 3) {
            rc = !file_mode(argv[1], argv[2]);
        } else {
#ifdef __amigaos__
            test_base();
            test_expunge();
            if (!ZSTDBase) return 20;
            CHECK(registers_kept());
#endif
            test_simple();
            test_contexts();
            test_streams();
            test_dictionaries();
            printf("library: %d checks, %d failures\n", checks, failures);
            rc = failures != 0;
        }
    }
    free(src);
    free(cmp);
    free(out);
#ifdef __amigaos__
    CloseLibrary(ZSTDBase);
#endif
    return rc ? 20 : 0;
}
