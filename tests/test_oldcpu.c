/* Run on a 68000 next to the 68020 build: it may not open. */
#include <stdio.h>
#include <proto/exec.h>

int main(void)
{
    static const char *const names[] = { "zstd.library" };
    int i, opened = 0;
    for (i = 0; i < 1; i++) {
        struct Library *lib = OpenLibrary((CONST_STRPTR)names[i], 0);
        if (lib) { printf("FAIL: %s opened\n", names[i]); CloseLibrary(lib); opened++; }
    }
    printf("wrong CPU: %d of 1 libraries opened\n", opened);
    return opened ? 10 : 0;
}
