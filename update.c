/* Updates without the installer. The page downloads a small file with everything except the engine and hands it over (front.c);
   it is unpacked into data\update\new, and put in place when the browser is closed. If a step fails, the old files come back. */
#include "xpcompat.h"
#include <windows.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>

const wchar_t *lb_update_dir;
static void at(WCHAR *o, const WCHAR *name) { PathCombineW(o, lb_update_dir, name); }
static int is(const WCHAR *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static void wipe(const WCHAR *name)   /* only inside data\update */
{
    WCHAR p[MAX_PATH + 2] = {0}; at(p, name);
    if (!is(p)) return;
    p[lstrlenW(p) + 1] = 0;
    SHFILEOPSTRUCTW o = { .wFunc = FO_DELETE, .pFrom = p, .fFlags = FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI };
    SHFileOperationW(&o);
}
int update_flag(const wchar_t *name)
{
    WCHAR p[MAX_PATH]; CreateDirectoryW(lb_update_dir, NULL); at(p, name);
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    CloseHandle(h); return 0;
}
static int allowed(const char *n)
{
    for (const char *p = n; *p; p++) if (!isalnum((unsigned char)*p) && !strchr("._-/", *p)) return 0;
    if (strstr(n, "..") || strlen(n) > 60) return 0;
    if (!strcmp(n, "LiteBrowser.exe")) return 1;
    const char *s = strchr(n, '/');
    if (!s) return strlen(n) > 4 && !strcmp(n + strlen(n) - 4, ".txt");
    return (!strncmp(n, "app/", 4) || !strncmp(n, "notes/", 6)) && s[1] && !strchr(s + 1, '/');
}
/* "LBU1", then for each file: length of the name (1 byte), name, size (4 bytes, low first), contents */
int update_unpack(const unsigned char *b, int n)
{
    WCHAR p[MAX_PATH], d[MAX_PATH], w[80]; int o = 4, exe = 0, app = 0, notes = 0;
    if (n < 10 || memcmp(b, "LBU1", 4)) return -1;
    at(p, L"ready"); DeleteFileW(p);
    CreateDirectoryW(lb_update_dir, NULL); wipe(L"new");
    at(d, L"new"); if (!CreateDirectoryW(d, NULL)) return -1;
    PathCombineW(p, d, L"app"); CreateDirectoryW(p, NULL); PathCombineW(p, d, L"notes"); CreateDirectoryW(p, NULL);
    while (o < n) {
        char name[256]; int l = b[o++]; unsigned size; DWORD done;
        if (!l || o + l + 4 > n) return -1;
        memcpy(name, b + o, l); name[l] = 0; o += l;
        size = b[o] | b[o+1] << 8 | b[o+2] << 16 | (unsigned)b[o+3] << 24; o += 4;
        if (size > (unsigned)(n - o) || !allowed(name)) return -1;
        for (int i = 0; i <= l; i++) w[i] = name[i] == '/' ? '\\' : name[i];
        PathCombineW(p, d, w);
        HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) return -1;
        int ok = WriteFile(h, b + o, size, &done, NULL) && done == size; CloseHandle(h);
        if (!ok) return -1;
        o += size;
        if (!strcmp(name, "LiteBrowser.exe")) exe = size > 100000 && b[o - size] == 'M';
        if (!strcmp(name, "app/manifest.json")) app = 1;
        if (!strcmp(name, "notes/manifest.json")) notes = 1;
    }
    return exe && app && notes ? update_flag(L"ready") : -1;
}
int update_wants_restart(void)
{
    WCHAR p[MAX_PATH]; at(p, L"restart");
    int r = is(p); DeleteFileW(p); return r;
}
static int move(const WCHAR *a, const WCHAR *b)
{
    for (int i = 0; i < 20; i++) { if (MoveFileExW(a, b, 0)) return 1; Sleep(250); }   /* an antivirus may still be reading */
    return 0;
}
int update_apply(const WCHAR *dir)
{
    static const WCHAR *T[] = { L"app", L"notes", L"LiteBrowser.exe" };
    WCHAR f[MAX_PATH], nw[MAX_PATH], old[MAX_PATH], a[MAX_PATH], b[MAX_PATH], c[MAX_PATH]; int i;
    at(f, L"ready"); if (!is(f)) return 0;
    DeleteFileW(f); wipe(L"old"); at(nw, L"new"); at(old, L"old");
    if (!CreateDirectoryW(old, NULL)) return 0;
    for (i = 0; i < 3; i++) {
        PathCombineW(a, dir, T[i]); PathCombineW(b, old, T[i]); PathCombineW(c, nw, T[i]);
        if (is(a) && !move(a, b)) break;
        if (!move(c, a)) { move(b, a); break; }
    }
    if (i < 3) {   /* everything back as it was */
        while (--i >= 0) { PathCombineW(a, dir, T[i]); PathCombineW(b, old, T[i]); PathCombineW(c, nw, T[i]); move(a, c); move(b, a); }
        return 0;
    }
    WIN32_FIND_DATAW d; PathCombineW(c, nw, L"*.txt");
    HANDLE h = FindFirstFileW(c, &d);
    if (h != INVALID_HANDLE_VALUE) { do { PathCombineW(c, nw, d.cFileName); PathCombineW(a, dir, d.cFileName); MoveFileExW(c, a, MOVEFILE_REPLACE_EXISTING); } while (FindNextFileW(h, &d)); FindClose(h); }
    return 1;
}
void update_clean(void) { WCHAR p[MAX_PATH]; at(p, L"restart"); DeleteFileW(p); wipe(L"old"); }
