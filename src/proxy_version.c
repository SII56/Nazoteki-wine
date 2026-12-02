#include <windows.h>
#include <stdio.h>
#include <stdarg.h>

/*
 * Proxy "version.dll" used by the demo.
 *
 * It exports the standard version.dll API and forwards every call to the
 * real system DLL. On Windows, an app-local version.dll wins the DLL search
 * order, so this file gets loaded instead of the system one.
 *
 * Under Wine/Proton the loader prefers its builtin version.dll, so this
 * file is ignored unless an explicit DLL override is set. That difference
 * is exactly what the demo shows.
 */

static HMODULE g_real;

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

static FARPROC resolve(const char *name) {
    if (!g_real) {
        g_real = LoadLibraryW(L"C:\\Windows\\System32\\version.dll");
        if (!g_real) {
            dlog("[proxy] LoadLibrary(real version.dll) failed: %lu",
                 (unsigned long)GetLastError());
        }
    }
    return g_real ? GetProcAddress(g_real, name) : NULL;
}

/* Each export logs its name and forwards to the real DLL. */
#define FWD(ret, name, params, args)                                  \
    __declspec(dllexport) ret WINAPI name params {                    \
        typedef ret (WINAPI *fn_t) params;                            \
        fn_t _fn = (fn_t)resolve(#name);                              \
        dlog("[proxy] " #name);                                       \
        return _fn ? _fn args : (ret)0;                               \
    }

FWD(DWORD, GetFileVersionInfoSizeA, (LPCSTR a, LPDWORD b), (a, b))
FWD(DWORD, GetFileVersionInfoSizeW, (LPCWSTR a, LPDWORD b), (a, b))
FWD(DWORD, GetFileVersionInfoSizeExA, (DWORD f, LPCSTR a, LPDWORD b), (f, a, b))
FWD(DWORD, GetFileVersionInfoSizeExW, (DWORD f, LPCWSTR a, LPDWORD b), (f, a, b))
FWD(BOOL,  GetFileVersionInfoA, (LPCSTR a, DWORD h, DWORD l, LPVOID d), (a, h, l, d))
FWD(BOOL,  GetFileVersionInfoW, (LPCWSTR a, DWORD h, DWORD l, LPVOID d), (a, h, l, d))
FWD(BOOL,  GetFileVersionInfoExA, (DWORD f, LPCSTR a, DWORD h, DWORD l, LPVOID d), (f, a, h, l, d))
FWD(BOOL,  GetFileVersionInfoExW, (DWORD f, LPCWSTR a, DWORD h, DWORD l, LPVOID d), (f, a, h, l, d))
FWD(DWORD, VerFindFileA, (DWORD u, LPSTR a, LPSTR b, LPSTR c, LPSTR d, PUINT e, LPSTR g, PUINT h), (u, a, b, c, d, e, g, h))
FWD(DWORD, VerFindFileW, (DWORD u, LPWSTR a, LPWSTR b, LPWSTR c, LPWSTR d, PUINT e, LPWSTR g, PUINT h), (u, a, b, c, d, e, g, h))
FWD(DWORD, VerInstallFileA, (DWORD u, LPSTR a, LPSTR b, LPSTR c, LPSTR d, LPSTR e, LPSTR g, PUINT h), (u, a, b, c, d, e, g, h))
FWD(DWORD, VerInstallFileW, (DWORD u, LPWSTR a, LPWSTR b, LPWSTR c, LPWSTR d, LPWSTR e, LPWSTR g, PUINT h), (u, a, b, c, d, e, g, h))
FWD(DWORD, VerLanguageNameA, (DWORD l, LPSTR b, DWORD c), (l, b, c))
FWD(DWORD, VerLanguageNameW, (DWORD l, LPWSTR b, DWORD c), (l, b, c))
FWD(BOOL,  VerQueryValueA, (LPCVOID b, LPCSTR s, LPVOID *p, PUINT n), (b, s, p, n))
FWD(BOOL,  VerQueryValueW, (LPCVOID b, LPCWSTR s, LPVOID *p, PUINT n), (b, s, p, n))

/*
 * Advanced: undocumented export.
 *
 * The real Windows version.dll exports GetFileVersionInfoByHandle, Wine does
 * not. A proxy that needs it must degrade gracefully instead of calling
 * ExitProcess the way some cracked DLLs do.
 */
__declspec(dllexport) BOOL WINAPI GetFileVersionInfoByHandle(HANDLE h,
                                                             LPCVOID d,
                                                             DWORD l) {
    typedef BOOL (WINAPI *fn_t)(HANDLE, LPCVOID, DWORD);
    fn_t f = (fn_t)resolve("GetFileVersionInfoByHandle");
    dlog("[proxy] GetFileVersionInfoByHandle (undocumented)");
    if (!f) {
        dlog("[proxy] WARN: real version.dll has no such export, returning FALSE");
        return FALSE;
    }
    return f(h, d, l);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    (void)inst;
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        dlog("[proxy] === DLL_PROCESS_ATTACH: proxy loaded ===");
    }
    return TRUE;
}
