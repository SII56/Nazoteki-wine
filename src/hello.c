#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

/*
 * Minimal 32-bit Windows EXE used by the demo.
 *
 * It calls version.dll on purpose, so the PE import table references
 * VERSION.dll. That makes it a target for a proxy-DLL (hijacking) test.
 *
 * Output goes to stdout and to demo.log, because Wine/Proton launched from
 * a terminal sometimes drops guest stdout (e.g. Steam runtime).
 */
static void dlog(const char *fmt, ...) {
    va_list ap;
    FILE *f = fopen("demo.log", "a");
    if (f) {
        va_start(ap, fmt);
        vfprintf(f, fmt, ap);
        va_end(ap);
        fputc(0x0A, f);
        fclose(f);
    }
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
    fflush(stdout);
}

int main(void) {
    DWORD dummy = 0;

    dlog("[app] calling into version.dll...");

    DWORD sz = GetFileVersionInfoSizeW(L"C:\\Windows\\System32\\version.dll",
                                       &dummy);
    dlog("[app] GetFileVersionInfoSizeW -> %lu", (unsigned long)sz);

    if (sz) {
        void *block = malloc(sz);
        if (block) {
            if (GetFileVersionInfoW(L"C:\\Windows\\System32\\version.dll",
                                    0, sz, block)) {
                dlog("[app] loaded version block (%lu bytes)",
                     (unsigned long)sz);
            }
            free(block);
        }
    }

    dlog("[app] done");
    return 0;
}
