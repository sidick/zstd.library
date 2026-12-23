/* Times zstd.library at the settings the XPK packer uses. It runs on emulated
 * and real Amigas (Kickstart 2.0 up):
 *   bench [LIBRARY] [CACHES]   default zstd.library; needs bench.dat beside it
 * With CACHES it turns the CPU's caches on for the run, for a machine started
 * without SetPatch. It otherwise leaves them as they are.
 * tools/bench.py makes bench.dat and runs this under Copperline. Lines that
 * start with "#" describe the machine, the others are
 *   name, bytes in, bytes out, pack time, unpack time
 * in units of 16 E-clock ticks: 32 bits of single ticks are only 100 minutes,
 * and level 19 can take longer. */
#include <string.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <devices/timer.h>
#include <dos/dos.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/zstd.h>
#include <proto/timer.h>

#define CHUNK (128UL * 1024)

extern struct ExecBase *SysBase;
struct Library *ZSTDBase;
struct Device *TimerBase;

static const struct { const char *name; int level; } sets[] = {
    { "fast5", -5 }, { "level1", 1 }, { "level3", 3 },
    { "level7", 7 }, { "level9", 9 }, { "level19", 19 }
};
#define SETS (sizeof sets / sizeof *sets)

/* dos.library's output: printf() would need the maths libraries. Every number
 * is a longword. */
#define say(fmt, ...) do { LONG a_[] = { __VA_ARGS__ }; \
    VPrintf((CONST_STRPTR)(fmt), a_); } while (0)

static unsigned long long now(ULONG *rate)
{
    struct EClockVal e;
    *rate = ReadEClock(&e);
    return (unsigned long long)e.ev_hi << 32 | e.ev_lo;
}

/* movec cacr,d0; rte. Supervisor() calls it. The bits differ between CPUs. */
static const UWORD read_cacr[] = { 0x4E7A, 0x0002, 0x4E73 };

/* Whether the CPU's own library is there, and the data cache in copyback mode:
 * on a 68040 or 68060 the speeds depend on both. The cache can still be
 * write-through for some addresses, if the MMU tables say so. */
static void say_cpu(void)
{
    static const char *const names[] = { "68060.library", "68040.library", "mmu.library" };
    ULONG cacr = CacheControl(0, 0), i;
    if (SysBase->AttnFlags & AFF_68020)
        say("# CACR register %08lx\n", Supervisor((ULONG (*)())(ULONG)read_cacr));
    say("# data cache %s, copyback %s\n", (LONG)(cacr & CACRF_EnableD ? "on" : "off"),
        (LONG)(cacr & CACRF_CopyBack ? "on" : "off"));
    for (i = 0; i < sizeof names / sizeof *names; i++) {
        struct Library *lib;
        LONG version = 0, revision = 0;
        Forbid();
        lib = (struct Library *)FindName(&SysBase->LibList, (CONST_STRPTR)names[i]);
        if (lib) { version = lib->lib_Version; revision = lib->lib_Revision; }
        Permit();
        if (lib) say("# %s %ld.%ld is loaded\n", (LONG)names[i], version, revision);
        else say("# %s is not loaded\n", (LONG)names[i]);
    }
}

int main(int argc, char **argv)
{
    static struct timerequest req;
    static struct { ULONG in, out; unsigned long long pack, unpack; } sum[SETS];
    static UBYTE failed[SETS];
    ULONG rate = 0, n, i, cap, copied = 0, copyticks = 0;
    unsigned long long t0, t1, t2;
    char *src, *dst, *back;
    ZSTD_CCtx *cc;
    ZSTD_DCtx *dc;
    int rc = 20;
    ULONG caches = CACRF_EnableI | CACRF_EnableD | CACRF_IBE | CACRF_DBE | CACRF_CopyBack, before = 0;
    BPTR f;

    ZSTDBase = OpenLibrary((CONST_STRPTR)(argc > 1 ? argv[1] : "zstd.library"), 1);
    if (!ZSTDBase) { say("cannot open the library\n", 0); return 20; }
    if (OpenDevice((CONST_STRPTR)TIMERNAME, UNIT_ECLOCK, (struct IORequest *)&req, 0)) return 20;
    TimerBase = req.tr_node.io_Device;
    cap = ZSTD_compressBound(CHUNK);
    src = AllocMem(CHUNK, MEMF_PUBLIC);
    back = AllocMem(CHUNK, MEMF_PUBLIC);
    dst = AllocMem(cap, MEMF_PUBLIC);
    cc = ZSTD_createCCtx();
    dc = ZSTD_createDCtx();
    f = Open((CONST_STRPTR)"bench.dat", MODE_OLDFILE);
    if (argc > 2) before = CacheControl(caches, caches);
    if (!src || !back || !dst || !cc || !dc) say("not enough memory\n", 0);
    else if (!f) say("cannot open bench.dat\n", 0);
    else {
        now(&rate);
        say("# %s", (LONG)ZSTDBase->lib_IdString);
        say("# exec %ld.%ld attn %04lx cacr %08lx eclock %ld\n",
            SysBase->LibNode.lib_Version, SysBase->LibNode.lib_Revision,
            SysBase->AttnFlags, CacheControl(0, 0), rate);
        say_cpu();
        say("# memory: data %s at %08lx, library at %08lx\n",
            (LONG)(TypeOfMem(src) & MEMF_CHIP ? "chip" : "fast"),
            (LONG)src, (LONG)ZSTDBase);
        rc = 0;
        while (Read(f, &n, 4) == 4 && n <= CHUNK && Read(f, src, n) == (LONG)n) {
            t0 = now(&rate);
            CopyMem(src, back, n);
            t1 = now(&rate);
            copied += n;
            copyticks += t1 - t0;
            for (i = 0; i < SETS; i++) {
                size_t packed, len;
                if (failed[i]) continue;
                memset(back, 0, n);
                t0 = now(&rate);
                packed = ZSTD_compressCCtx(cc, dst, cap, src, n, sets[i].level);
                t1 = now(&rate);
                len = ZSTD_decompressDCtx(dc, back, n, dst, packed);
                t2 = now(&rate);
                if (ZSTD_isError(packed)) {
                    /* On a small machine: this level has no result. */
                    say("# %s: %s\n", (LONG)sets[i].name, (LONG)ZSTD_getErrorName(packed));
                    failed[i] = 1;
                    continue;
                }
                if (len != n || memcmp(src, back, n)) {
                    say("WRONG DATA: %s\n", (LONG)sets[i].name);
                    rc = 20;
                }
                sum[i].in += n;
                sum[i].out += packed;
                sum[i].pack += t1 - t0;
                sum[i].unpack += t2 - t1;
            }
        }
        say("# memory in use: pack %lu, unpack %lu\n", ZSTD_sizeof_CCtx(cc), ZSTD_sizeof_DCtx(dc));
        say("# CopyMem: %lu bytes in %lu ticks\n", copied, copyticks);
        for (i = 0; i < SETS; i++) if (!failed[i])
            say("%s %lu %lu %lu %lu\n", (LONG)sets[i].name, sum[i].in, sum[i].out,
                (ULONG)(sum[i].pack >> 4), (ULONG)(sum[i].unpack >> 4));
    }
    if (argc > 2) CacheControl(before, caches);
    if (f) Close(f);
    ZSTD_freeDCtx(dc);
    ZSTD_freeCCtx(cc);
    if (dst) FreeMem(dst, cap);
    if (back) FreeMem(back, CHUNK);
    if (src) FreeMem(src, CHUNK);
    CloseDevice((struct IORequest *)&req);
    CloseLibrary(ZSTDBase);
    return rc;
}
