#ifndef ZSTD_LIBRARY_VERSION_H
#define ZSTD_LIBRARY_VERSION_H
/* The library's own numbers, not zstd's. The version goes up only when functions
 * are added, so OpenLibrary("zstd.library", n) guarantees those of version n. The
 * revision goes up for every other release, zstd updates included, and restarts
 * at 0 with a new version. The date is day.month.year. */
#define LIB_VERSION  1
#define LIB_REVISION 0
#define LIB_DATE     "22.12.2026"

#define LIB_STR2(x) #x
#define LIB_STR(x) LIB_STR2(x)
#ifdef NEEDS_68020
#define LIB_BUILD "68020"
#else
#define LIB_BUILD "68000"
#endif
/* Needs zstd.h. */
#define LIB_IDSTRING "zstd.library " LIB_STR(LIB_VERSION) "." LIB_STR(LIB_REVISION) \
                     " (" LIB_DATE ") zstd " ZSTD_VERSION_STRING " " LIB_BUILD "\r\n"
#endif
