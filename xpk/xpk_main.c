/* xpkZSTD.library: Zstandard for XPK, through zstd.library.
 *
 * Format: each packed XPK chunk is one complete zstd frame, without zstd's own
 * checksum: XPK's chunk header has one, and both sizes. Chunks are independent, so
 * they can be unpacked in any order. */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/resident.h>
#include <exec/libraries.h>
#include <exec/execbase.h>
#include <dos/dos.h>
#include <xpk/xpksub.h>
#include <proto/exec.h>
#include <proto/zstd.h>
#include <zstd_errors.h>

#include "version.h"

#define NEEDS_ZSTDLIB 1           /* the zstd.library this needs */

struct ExecBase *SysBase;
struct Library *ZSTDBase;

struct SubBase {
    struct Library lib;
    BPTR seglist;
};

static const char libName[] = "xpkZSTD.library";
static const char libId[] = SUB_IDSTRING;
static const char verTag[] __attribute__((used)) = "$VER: " SUB_IDSTRING;

/* The packing modes. Speeds are KB/s for a 68060 at 50 MHz, estimated with
 * volamos and not measured on a real Amiga. Ratios are for the Canterbury
 * corpus. Memory is what the default chunk size takes. */
#define CHUNK_K    128
#define UNPACK_MEM 95802

static const BYTE levels[] = { -5, 1, 3, 7, 9, 19 };
static const struct XpkMode modes[] = {
    { (struct XpkMode *)&modes[1],  19, 0,  529968, UNPACK_MEM, 685, 2269, 531, CHUNK_K, "fastest" },
    { (struct XpkMode *)&modes[2],  39, 0,  546352, UNPACK_MEM, 482, 1683, 752, CHUNK_K, "fast" },
    { (struct XpkMode *)&modes[3],  59, 0,  906800, UNPACK_MEM, 331, 1489, 765, CHUNK_K, "medium" },
    { (struct XpkMode *)&modes[4],  79, 0, 1168944, UNPACK_MEM, 123, 1440, 775, CHUNK_K, "good" },
    { (struct XpkMode *)&modes[5],  94, 0, 1168944, UNPACK_MEM,  83, 1478, 777, CHUNK_K, "better" },
    { NULL,                        100, 0, 2880174, UNPACK_MEM,  12, 1288, 799, CHUNK_K, "best" }
};

static const struct XpkInfo info = {
    1,                               /* info version */
    SUB_VERSION,
    0,                               /* any master */
    1,                               /* modes version */
    (STRPTR)"ZSTD",
    (STRPTR)"Zstandard",
    (STRPTR)"High compression that still unpacks quickly",
    0x5A535444UL,                    /* 'ZSTD' */
    XPKIF_PK_CHUNK | XPKIF_UP_CHUNK | XPKIF_MODES,
    16UL * 1024 * 1024,              /* largest chunk */
    64,                              /* smallest: less is stored as it is */
    CHUNK_K * 1024UL,
    (STRPTR)"Packing", (STRPTR)"Unpacking", (STRPTR)"Packed", (STRPTR)"Unpacked",
    50,                              /* default mode */
    0,
    (struct XpkMode *)modes,
    { 0 }
};

static const struct XpkInfo *PackerInfo(void) { return &info; }

/* xsp_Sub[]: the zstd context, made for the first chunk and kept for the rest,
 * and which of levels[] is in use. */
#define CCTX(p)    ((ZSTD_CCtx *)(p)->xsp_Sub[0])
#define DCTX(p)    ((ZSTD_DCtx *)(p)->xsp_Sub[0])
#define SETTING(p) ((p)->xsp_Sub[1])

static void PackFree(struct XpkSubParams *p __asm("a0"))
{
    ZSTD_freeCCtx(CCTX(p));          /* NULL is fine */
    p->xsp_Sub[0] = 0;
}

static LONG PackReset(struct XpkSubParams *p __asm("a0"))
{
    (void)p;                         /* nothing carries over between chunks */
    return XPKERR_OK;
}

static LONG PackChunk(struct XpkSubParams *p __asm("a0"))
{
    ULONG cap;

    if (!CCTX(p)) {
        ULONG n = 0;
        while (n < sizeof modes / sizeof *modes - 1 && p->xsp_Mode > modes[n].xm_Upto) n++;
        SETTING(p) = n;
        p->xsp_Sub[0] = (ULONG)ZSTD_createCCtx();
        if (!CCTX(p)) return XPKERR_NOMEM;
    }
    /* A result no smaller than the input is no use: XPK stores that chunk. */
    if (p->xsp_InLen < 2 || p->xsp_InLen > info.xi_MaxPkInChunk) return XPKERR_EXPANSION;
    cap = p->xsp_InLen - 1;
    if (cap > p->xsp_OutBufLen) cap = p->xsp_OutBufLen;

    for (;;) {
        size_t len = ZSTD_compressCCtx(CCTX(p), p->xsp_OutBuf, cap, p->xsp_InBuf,
                                       p->xsp_InLen, levels[SETTING(p)]);
        if (!ZSTD_isError(len)) {
            p->xsp_OutLen = len;
            return XPKERR_OK;
        }
        switch (ZSTD_getErrorCode(len)) {
        case ZSTD_error_dstSize_tooSmall:
            return XPKERR_EXPANSION;
        case ZSTD_error_memory_allocation:
            /* Stepping down: a lower level needs less, and stays for the rest. */
            if (!(p->xsp_Flags & XSF_STEPDOWN) || SETTING(p) == 0) return XPKERR_NOMEM;
            SETTING(p)--;
            break;
        default:
            return XPKERR_UNKNOWN;
        }
    }
}

/* xsp_OutLen is the unpacked size. The buffer is only sure to be that long. */
static LONG UnpackChunk(struct XpkSubParams *p __asm("a0"))
{
    size_t len;
    if ((LONG)p->xsp_InLen <= 0 || (LONG)p->xsp_OutLen < 0) return XPKERR_CORRUPTPKD;
    if (p->xsp_OutLen > p->xsp_OutBufLen) return XPKERR_SMALLBUF;
    if (!DCTX(p)) {
        p->xsp_Sub[0] = (ULONG)ZSTD_createDCtx();
        if (!DCTX(p)) return XPKERR_NOMEM;
    }
    len = ZSTD_decompressDCtx(DCTX(p), p->xsp_OutBuf, p->xsp_OutLen, p->xsp_InBuf, p->xsp_InLen);
    if (len == p->xsp_OutLen) return XPKERR_OK;
    return ZSTD_getErrorCode(len) == ZSTD_error_memory_allocation ? XPKERR_NOMEM
                                                                  : XPKERR_CORRUPTPKD;
}

static void UnpackFree(struct XpkSubParams *p __asm("a0"))
{
    ZSTD_freeDCtx(DCTX(p));
    p->xsp_Sub[0] = 0;
}

/* Open, Close and Expunge are called under Forbid(). */

static struct Library *LibOpen(struct SubBase *base __asm("a6"))
{
    base->lib.lib_OpenCnt++;
    base->lib.lib_Flags &= ~LIBF_DELEXP;
    return &base->lib;
}

static void freeBase(struct SubBase *base)
{
    FreeMem((char *)base - base->lib.lib_NegSize,
            base->lib.lib_NegSize + base->lib.lib_PosSize);
}

static BPTR LibExpunge(struct SubBase *base __asm("a6"))
{
    BPTR seg;
    if (base->lib.lib_OpenCnt) {
        base->lib.lib_Flags |= LIBF_DELEXP;
        return 0;
    }
    seg = base->seglist;
    Remove(&base->lib.lib_Node);
    CloseLibrary(ZSTDBase);
    freeBase(base);
    return seg;
}

static BPTR LibClose(struct SubBase *base __asm("a6"))
{
    if (--base->lib.lib_OpenCnt == 0 && (base->lib.lib_Flags & LIBF_DELEXP))
        return LibExpunge(base);
    return 0;
}

static ULONG LibReserved(void) { return 0; }

/* As in library/lib_main.c, compiled for the 68000 to check for a 68020.
 * Without zstd.library this one does not open, and XPK says it is missing. */
static struct Library *LibInit(struct SubBase *base __asm("d0"),
                               BPTR seg __asm("a0"),
                               struct ExecBase *sys __asm("a6"))
{
    SysBase = sys;
#ifdef NEEDS_68020
    if (!(sys->AttnFlags & AFF_68020)) {
        freeBase(base);
        return NULL;
    }
#endif
    ZSTDBase = OpenLibrary((CONST_STRPTR)"zstd.library", NEEDS_ZSTDLIB);
    if (!ZSTDBase) {
        freeBase(base);
        return NULL;
    }
    base->seglist = seg;
    base->lib.lib_Node.ln_Type = NT_LIBRARY;
    base->lib.lib_Node.ln_Name = (char *)libName;
    base->lib.lib_Flags = LIBF_SUMUSED | LIBF_CHANGED;
    base->lib.lib_Version = SUB_VERSION;
    base->lib.lib_Revision = SUB_REVISION;
    base->lib.lib_IdString = (APTR)libId;
    return &base->lib;
}

static const APTR vectors[] = {
    (APTR)LibOpen, (APTR)LibClose, (APTR)LibExpunge, (APTR)LibReserved,
    (APTR)PackerInfo, (APTR)PackChunk, (APTR)PackFree, (APTR)PackReset,
    (APTR)UnpackChunk, (APTR)UnpackFree,
    (APTR)-1
};

static const APTR initTable[4] = {
    (APTR)sizeof(struct SubBase), (APTR)vectors, NULL, (APTR)LibInit
};

const struct Resident romTag __attribute__((used)) = {
    RTC_MATCHWORD, (struct Resident *)&romTag, (APTR)(&romTag + 1),
    RTF_AUTOINIT, SUB_VERSION, NT_LIBRARY, 0,
    (char *)libName, (char *)libId, (APTR)initTable
};
