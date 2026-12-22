// The headers from C++, with the two kinds of call that have macros of their own.
#include <stdio.h>
#include <proto/exec.h>
#include <proto/zstd.h>

struct Library *ZSTDBase;

int main()
{
    static char src[60000], dst[1000];
    ZSTDBase = OpenLibrary((CONST_STRPTR)"zstd.library", 1);
    if (!ZSTDBase) return 20;
    size_t c = ZSTD_compress(dst, sizeof dst, src, sizeof src, 3);
    ZSTD_bounds b = ZSTD_cParam_getBounds(ZSTD_c_compressionLevel);
    bool ok = !ZSTD_isError(c) && ZSTD_getFrameContentSize(dst, c) == sizeof src &&
              b.error == 0 && b.upperBound == ZSTD_maxCLevel();
    CloseLibrary(ZSTDBase);
    printf("C++: %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 20;
}
