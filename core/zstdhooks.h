/* Included before every upstream file (-include), so that zstd takes its memory
 * from the hooks and never from the C library. zstd_deps.h allows for this. */
#ifndef ZSTDHOOKS_H
#define ZSTDHOOKS_H
#include <stddef.h>

typedef struct {
    void *(*alloc)(size_t size);  /* NULL on failure */
    void  (*release)(void *ptr);  /* never called with NULL */
} zstdc_allocator;

/* Install allocation hooks. Call once before any other call, never while other
 * tasks are inside the codec. NULL restores the C library, or with
 * ZSTDC_NO_STDLIB makes every allocation fail. */
void zstdc_set_allocator(const zstdc_allocator *a);

void *zstdc_malloc(size_t size);
void *zstdc_calloc(size_t n, size_t size);
void  zstdc_free(void *ptr);

#define ZSTD_DEPS_MALLOC
#define ZSTD_malloc(s)    zstdc_malloc(s)
#define ZSTD_calloc(n, s) zstdc_calloc((n), (s))
#define ZSTD_free(p)      zstdc_free(p)
#endif
