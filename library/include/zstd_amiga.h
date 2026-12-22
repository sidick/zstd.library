/* What zstd.library adds to zstd.h. <proto/zstd.h> includes both. */
#ifndef ZSTD_AMIGA_H
#define ZSTD_AMIGA_H
#include <zstd.h>

/* A library vector cannot return a struct, so the library fills one in. */
#ifdef __cplusplus
extern "C" {
#endif
void ZSTD_cParam_getBoundsA(ZSTD_bounds *bounds, ZSTD_cParameter cParam);
void ZSTD_dParam_getBoundsA(ZSTD_bounds *bounds, ZSTD_dParameter dParam);
#ifdef __cplusplus
}
#endif

/* The usual names, for programs that call the library. */
#if defined(__GNUC__) && !defined(ZSTD_AMIGA_NO_MACROS)
#define ZSTD_cParam_getBounds(p) \
    (__extension__({ ZSTD_bounds b_; ZSTD_cParam_getBoundsA(&b_, (p)); b_; }))
#define ZSTD_dParam_getBounds(p) \
    (__extension__({ ZSTD_bounds b_; ZSTD_dParam_getBoundsA(&b_, (p)); b_; }))
#endif

/* The toolchain's LP2() does not suit a 64-bit result: that comes in d0 and d1,
 * and the macro has d1 as an output of its own too, so the compiler may use the
 * wrong one. The build puts this in inline/zstd.h instead. */
#ifdef __GNUC__
#define ZSTD_LP2_64(offs, rt, name, t1, v1, r1, t2, v2, r2, bt, bn) \
(__extension__({ \
    t1 _##name##_v1 = (v1); \
    t2 _##name##_v2 = (v2); \
    rt _##name##_re2 = (__extension__({ \
        register int _a0 __asm("a0"); \
        register int _a1 __asm("a1"); \
        register rt _##name##_re __asm("d0"); \
        register void *const _##name##_bn __asm("a6") = (bn); \
        register t1 _n1 __asm(#r1) = _##name##_v1; \
        register t2 _n2 __asm(#r2) = _##name##_v2; \
        __asm volatile ("jsr a6@(-"#offs":W)" \
            : "=r" (_##name##_re), "=r" (_a0), "=r" (_a1) \
            : "r" (_##name##_bn), "r" (_n1), "r" (_n2) \
            : "fp0", "fp1", "cc", "memory"); \
        _##name##_re; \
    })); \
    _##name##_re2; \
}))
#endif
#endif
