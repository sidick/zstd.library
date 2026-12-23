# Host build and test of the portable core.
CC     ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra
# One thread, no assembler, all memory through the hooks, and the context of
# ZSTD_compress() off the stack.
override CFLAGS += -Iupstream -Icore -include core/zstdhooks.h -DZSTD_DISABLE_ASM=1 \
                   -DZSTD_LEGACY_SUPPORT=0 -DZSTD_COMPRESS_HEAPMODE=1

# Per system: the amiga-dev container shares this directory.
B        = build/host-$(shell uname -s)
UPSTREAM = $(wildcard upstream/common/*.c upstream/compress/*.c upstream/decompress/*.c)
HEADERS  = $(wildcard upstream/*.h upstream/*/*.h core/*.h)
OBJS     = $(UPSTREAM:upstream/%.c=$(B)/%.o) $(B)/zstdcore.o

.PHONY: test asan clean
test: $(B)/test_core $(B)/host_client $(B)/test_corpus
	$(B)/test_core
	$(B)/host_client
	$(B)/test_corpus tests/
# In a directory of its own, so that it does not mix with the normal build.
asan:
	$(MAKE) test B=build/asan-$(shell uname -s) CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all"
$(B)/%.o: upstream/%.c $(HEADERS) Makefile
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c -o $@ $<
# xxhash.c has a malloc() of its own for streams nobody creates.
$(B)/common/xxhash.o: override CFLAGS += '-Dmalloc(s)=zstdc_malloc(s)' '-Dfree(p)=zstdc_free(p)'
$(B)/zstdcore.o: core/zstdcore.c $(HEADERS) Makefile
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/test_core: tests/test_core.c $(OBJS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $< $(OBJS)
$(B)/host_client: tests/test_library.c $(OBJS) $(HEADERS)
	$(CC) $(CFLAGS) -DZSTD_DISABLE_DEPRECATE_WARNINGS -o $@ $< $(OBJS)
$(B)/test_corpus: tests/test_corpus.c $(OBJS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $< $(OBJS)
clean:
	rm -rf build
