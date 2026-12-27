/* LiteBrowser: starts Supermium with a clean light profile and a local YouTube helper. */
#include "xpcompat.h"
#include <windows.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdio.h>
#include <getopt.h>

#define TITLE L"Лёгкий браузер"
int update_apply(const WCHAR *dir), update_wants_restart(void); void update_clean(void);   /* update.c */
int ciadpi_main(int argc, char **argv);
int register_winsvc(int c, char **v) { (void)c; (void)v; return 0; }

static WCHAR dir[MAX_PATH], ini[MAX_PATH], data[MAX_PATH], statef[MAX_PATH], keyf[MAX_PATH], updir[MAX_PATH];

/* ways to send the first packet so that the provider's filter cannot read the site name */
static const char *WAYS[] = {
    "-s1+s -d3+s",
    "-d1 -s1+s -d3+s -s6+s -d9+s -s12+s -d15+s -s20+s -d25+s -s30+s",
    "-d1 -d3+s -s6+s -d9+s -s12+s -d15+s -s20+s -d25+s -s30+s -d35+s -r1+s",
    "-f1+s -t6",
    "-d1 -f-1 -t5 -n www.google.com",
    "-o1 -r-5+s",
    "-q1 -r25+s",
    "-d1 -s1+s -r1+s",
    "-d1 -d1+s",
    "-o1 -d3+s -r1+s",
    "-f-1 -t4 -Qr -r1+s",
    "-r1+s",
};
#define NW ((int)(sizeof(WAYS)/sizeof(*WAYS)))
#define NF 2    /* before them: two ways of front.c, for the video servers only */
static int order[NW], way_now, step_now; static DWORD born;

/* file: step (what the "another way" button counts), then the way that opens the site */
static void keep(void)
{
    HANDLE h = CreateFileW(statef, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    char c[2] = { 'a' + step_now, 'a' + way_now }; DWORD w; WriteFile(h, c, 2, &w, NULL); CloseHandle(h);
}
void lb_best_group(int id)
{
    if (id < 0 || id >= NW) return;
    way_now = order[id]; keep();
}

/* the button on the start page: take the next way and start afresh (the launcher restarts this process) */
void lb_next_way(void)
{
    if (GetTickCount() - born < 1500) return;
    step_now = (step_now + 1) % (NF + NW);
    if (step_now >= NF) way_now = step_now - NF;
    keep();
    ExitProcess(0);
}

static int engine(int port, int vport)
{
    lb_only_encrypted = GetPrivateProfileIntW(L"main", L"OnlyEncrypted", 0, ini);
    static char line[4096], *av[400]; int ac = 0;
    HANDLE h = CreateFileW(statef, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { char c[2] = {0}; DWORD r; ReadFile(h, c, 2, &r, NULL); CloseHandle(h);
        if (r == 2 && c[0] >= 'a' && c[0] < 'a' + NF + NW && c[1] >= 'a' && c[1] < 'a' + NW) { step_now = c[0] - 'a'; way_now = c[1] - 'a'; } }
    born = GetTickCount();
    for (int i = 0; i < NW; i++) order[i] = (way_now + i) % NW;
    InitializeCriticalSection(&lb_dns_lock);
    front_mode = step_now < NF ? step_now + 1 : 0;
    if (vport) front_start(vport, port, keyf);
    snprintf(line, sizeof(line), "x -i 127.0.0.1 -p %d -X -U -c 500 -W 4:1:65536", port);
    const char *dbg = getenv("LB_DEBUG");
    if (dbg) strcat(line, " -x1");
    for (int i = 0; i < NW; i++) {
        if (i) strcat(line, " -At,s -Ls");
        strcat(line, " "); strcat(line, WAYS[order[i]]);
    }
    for (char *p = strtok(line, " "); p; p = strtok(NULL, " ")) av[ac++] = p;
    av[ac] = NULL;
    return ciadpi_main(ac, av);
}

static int exists(const WCHAR *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static int is64(void)
{
    typedef BOOL (WINAPI *F)(HANDLE, PBOOL); BOOL b = FALSE;
    F f = (F)(void *)GetProcAddress(GetModuleHandleW(L"kernel32"), "IsWow64Process");
    if (f) f(GetCurrentProcess(), &b);
    return b;
}
/* the 64-bit build cannot start on 32-bit Windows */
static int runnable(const WCHAR *p) { DWORD t; if (!exists(p)) return 0; return is64() || (GetBinaryTypeW(p, &t) && t == SCS_32BIT_BINARY); }

static int search(const WCHAR *d, int depth, WCHAR *out)
{
    WCHAR p[MAX_PATH]; WIN32_FIND_DATAW f;
    if (lstrlenW(d) > MAX_PATH - 20) return 0;
    PathCombineW(p, d, L"chrome.exe");
    if (runnable(p)) { lstrcpyW(out, p); return 1; }
    if (!depth) return 0;
    PathCombineW(p, d, L"*");
    HANDLE h = FindFirstFileW(p, &f); int ok = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != L'.' &&
           lstrlenW(d) + lstrlenW(f.cFileName) < MAX_PATH - 20) {
        PathCombineW(p, d, f.cFileName);
        ok = search(p, depth - 1, out);
    } while (!ok && FindNextFileW(h, &f));
    FindClose(h);
    return ok;
}
static int find_engine(WCHAR *out)
{
    static const WCHAR *P[] = { L"%ProgramFiles%\\Supermium", L"%ProgramW6432%\\Supermium", L"%ProgramFiles(x86)%\\Supermium",
        L"%LOCALAPPDATA%\\Supermium", L"%USERPROFILE%\\Local Settings\\Application Data\\Supermium" };
    WCHAR p[MAX_PATH];
    GetPrivateProfileStringW(L"main", L"Engine", L"", out, MAX_PATH, ini);
    if (out[0] && runnable(out)) return 1;
    PathCombineW(p, dir, L"engine");
    if (search(p, 5, out)) return 1;
    for (int i = 0; i < 5; i++) {
        ExpandEnvironmentStringsW(P[i], p, MAX_PATH);
        if (p[0] != L'%' && search(p, 3, out)) return 1;
    }
    if (MessageBoxW(NULL, L"Не найден движок Supermium.\n\n"
        L"1. Скачайте его с supermium.net (для XP и слабых компьютеров - 32-bit).\n"
        L"2. Установите и запустите эту программу ещё раз.\n\n"
        L"Уже установлен? Нажмите «ОК» и укажите файл chrome.exe в папке Supermium.",
        TITLE, MB_OKCANCEL | MB_ICONINFORMATION) != IDOK) return 0;
    OPENFILENAMEW o = { .lStructSize = sizeof(o) };
    out[0] = 0; o.lpstrFile = out; o.nMaxFile = MAX_PATH; o.lpstrFilter = L"chrome.exe\0chrome.exe\0"; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&o)) return 0;
    if (!runnable(out)) { MessageBoxW(NULL, L"Этот файл не подходит для вашей Windows. Нужна 32-битная версия Supermium.", TITLE, MB_ICONWARNING); return 0; }
    WritePrivateProfileStringW(L"main", L"Engine", out, ini);
    return 1;
}

static void seed(void)
{
    WCHAR p[MAX_PATH]; DWORD w;
    CreateDirectoryW(data, NULL);
    PathCombineW(p, data, L"Default"); CreateDirectoryW(p, NULL);
    PathAppendW(p, L"Preferences");
    static const char J[] = "{\"extensions\":{\"pinned_extensions\":[\"phnolnmegmagbfgnmieefcjohbdldoij\",\"hbmcpdlgjnjbpoalchgehnkodlhdlpjo\"],\"ui\":{\"developer_mode\":true}},\"intl\":{\"selected_languages\":\"ru-RU,ru,en-US,en\"},"
        "\"bookmark_bar\":{\"show_on_all_tabs\":false},\"translate\":{\"enabled\":false}}";
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, J, sizeof(J) - 1, &w, NULL); CloseHandle(h); }
    PathCombineW(p, data, L"Local State");
    static const char L[] = "{\"background_mode\":{\"enabled\":false}}";
    h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, L, sizeof(L) - 1, &w, NULL); CloseHandle(h); }
}

/* profiles made before the notebook appeared: put its icon next to ours, once */
static void pin_notes(void)
{
    WCHAR p[MAX_PATH], t[MAX_PATH], m[MAX_PATH]; DWORD w, n;
    PathCombineW(m, data, L"notes.pinned"); if (exists(m)) return;
    PathCombineW(p, data, L"Default\\Preferences"); PathCombineW(t, data, L"Default\\Preferences.lb");
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    n = GetFileSize(h, NULL);
    char *b = n < 50000000 ? HeapAlloc(GetProcessHeap(), 0, n + 1) : NULL;
    int ok = b && ReadFile(h, b, n, &w, NULL) && w == n; CloseHandle(h);
    if (ok) {
        static const char K[] = "\"pinned_extensions\":[\"", ID[] = "hbmcpdlgjnjbpoalchgehnkodlhdlpjo\",\"";
        b[n] = 0; char *a = strstr(b, K);
        if (a && !strstr(a, "hbmcpdlgjnjbpoalchgehnkodlhdlpjo")) {
            a += sizeof(K) - 1; h = CreateFileW(t, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            if (h != INVALID_HANDLE_VALUE) {
                ok = WriteFile(h, b, a - b, &w, NULL) && WriteFile(h, ID, sizeof(ID) - 1, &w, NULL) && WriteFile(h, a, n - (a - b), &w, NULL) && w == n - (a - b);
                CloseHandle(h);
                if (ok) MoveFileExW(t, p, MOVEFILE_REPLACE_EXISTING); else DeleteFileW(t);
            }
        }
        h = CreateFileW(m, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
}

static int free_port(void)
{
    struct sockaddr_in a = {0}; int l = sizeof(a), port = 0;
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (!bind(s, (struct sockaddr *)&a, sizeof(a)) && !getsockname(s, (struct sockaddr *)&a, &l)) port = ntohs(a.sin_port);
    closesocket(s);
    return port;
}
static int wait_port(int port)
{
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = htons(port);
    for (int i = 0; i < 50; i++) {
        SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
        int ok = !connect(s, (struct sockaddr *)&a, sizeof(a));
        closesocket(s);
        if (ok) return 1;
        Sleep(100);
    }
    return 0;
}
static HANDLE start_engine(int port, int vport, HANDLE job)
{
    WCHAR me[MAX_PATH], cmd[MAX_PATH + 40]; STARTUPINFOW si = { .cb = sizeof(si) }; PROCESS_INFORMATION pi;
    GetModuleFileNameW(NULL, me, MAX_PATH);
    _snwprintf(cmd, MAX_PATH + 39, L"\"%s\" --engine %d %d", me, port, vport);
    if (!CreateProcessW(me, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return NULL;
    if (job) AssignProcessToJobObject(job, pi.hProcess);
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

static void b64(const char *s, WCHAR *o)
{
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int n = (int)strlen(s);
    for (int i = 0; i < n; i += 3) {
        unsigned v = (unsigned char)s[i] << 16 | (i + 1 < n ? (unsigned char)s[i+1] << 8 : 0) | (i + 2 < n ? (unsigned char)s[i+2] : 0);
        *o++ = T[v >> 18]; *o++ = T[v >> 12 & 63]; *o++ = i + 1 < n ? T[v >> 6 & 63] : '='; *o++ = i + 2 < n ? T[v & 63] : '=';
    }
    *o = 0;
}

static void reg(const WCHAR *key, const WCHAR *name, const WCHAR *val)
{
    SHSetValueW(HKEY_CURRENT_USER, key, name, REG_SZ, val, (lstrlenW(val) + 1) * sizeof(WCHAR));
}
/* tells Windows that this is a browser; asks to make it the main one where Windows lets only the user choose */
static int set_default(void)
{
    WCHAR me[MAX_PATH], open[MAX_PATH + 20], icon[MAX_PATH + 4]; OSVERSIONINFOW v = { .dwOSVersionInfoSize = sizeof(v) };
    GetModuleFileNameW(NULL, me, MAX_PATH);
    _snwprintf(open, MAX_PATH + 19, L"\"%s\" \"%%1\"", me); _snwprintf(icon, MAX_PATH + 3, L"%s,0", me);
    #define CAP L"Software\\Clients\\StartMenuInternet\\LiteBrowser"
    reg(L"Software\\Classes\\LiteBrowserURL", NULL, TITLE);
    reg(L"Software\\Classes\\LiteBrowserURL", L"URL Protocol", L"");
    reg(L"Software\\Classes\\LiteBrowserURL\\DefaultIcon", NULL, icon);
    reg(L"Software\\Classes\\LiteBrowserURL\\shell\\open\\command", NULL, open);
    reg(CAP, NULL, TITLE);
    reg(CAP L"\\DefaultIcon", NULL, icon);
    reg(CAP L"\\shell\\open\\command", NULL, me);
    reg(CAP L"\\Capabilities", L"ApplicationName", TITLE);
    reg(CAP L"\\Capabilities", L"ApplicationDescription", L"Простой браузер без рекламы");
    reg(CAP L"\\Capabilities", L"ApplicationIcon", icon);
    reg(CAP L"\\Capabilities\\StartMenu", L"StartMenuInternet", L"LiteBrowser");
    reg(CAP L"\\Capabilities\\URLAssociations", L"http", L"LiteBrowserURL");
    reg(CAP L"\\Capabilities\\URLAssociations", L"https", L"LiteBrowserURL");
    reg(L"Software\\RegisteredApplications", L"LiteBrowser", CAP L"\\Capabilities");
    GetVersionExW(&v);
    int old = v.dwMajorVersion < 6 || (v.dwMajorVersion == 6 && v.dwMinorVersion < 2);
    if (old) {
        reg(L"Software\\Clients\\StartMenuInternet", NULL, L"LiteBrowser");
        static const WCHAR *P[] = { L"http", L"https" };
        for (int i = 0; i < 2; i++) {
            WCHAR k[200];
            wsprintfW(k, L"Software\\Classes\\%s\\shell\\open\\command", P[i]); reg(k, NULL, open);
            wsprintfW(k, L"Software\\Classes\\%s\\shell\\open\\ddeexec", P[i]); reg(k, NULL, L"");
            wsprintfW(k, L"Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\%s\\UserChoice", P[i]); reg(k, L"Progid", L"LiteBrowserURL");
        }
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    if (old) { MessageBoxW(NULL, L"Готово. Ссылки из почты и других программ теперь открываются в Лёгком браузере.", TITLE, MB_ICONINFORMATION); return 0; }
    MessageBoxW(NULL, L"Windows разрешает выбрать основной браузер только вам.\n\nСейчас откроется окно настроек. Найдите там «Веб-браузер» и выберите «Лёгкий браузер».", TITLE, MB_ICONINFORMATION);
    /* Windows 10 reports itself as 8 to programs, this value exists only since 10 */
    DWORD mj = 0, sz = sizeof(mj);
    if (!SHGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentMajorVersionNumber", NULL, &mj, &sz) && mj >= 10)
        ShellExecuteW(NULL, L"open", L"ms-settings:defaultapps", NULL, NULL, SW_SHOW);
    else ShellExecuteW(NULL, L"open", L"control.exe", L"/name Microsoft.DefaultPrograms /page pageDefaultProgram", NULL, SW_SHOW);
    return 0;
}

static int run_again(void)
{
    WCHAR me[MAX_PATH], cmd[MAX_PATH + 20]; STARTUPINFOW si = { .cb = sizeof(si) }; PROCESS_INFORMATION pi;
    PathCombineW(me, dir, L"LiteBrowser.exe"); _snwprintf(cmd, MAX_PATH + 19, L"\"%s\" --updated", me);
    if (CreateProcessW(me, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) { CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
    return 0;
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, LPWSTR args, int show)
{
    (void)hi; (void)hp; (void)show;
    WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
    GetModuleFileNameW(NULL, dir, MAX_PATH); PathRemoveFileSpecW(dir);
    PathCombineW(ini, dir, L"browser.ini"); PathCombineW(data, dir, L"data");
    PathCombineW(statef, data, L"youtube.step"); PathCombineW(keyf, data, L"video.key"); PathCombineW(updir, data, L"update"); lb_update_dir = updir;
    if (!wcsncmp(args, L"--engine ", 9)) { const WCHAR *v = StrChrW(args + 9, L' '); return engine(_wtoi(args + 9), v ? _wtoi(v + 1) : 0); }
    if (!lstrcmpW(args, L"--set-default")) return set_default();
    if (lstrlenW(dir) > 150) { MessageBoxW(NULL, L"Слишком длинный путь. Перенесите папку браузера, например, в C:\\LiteBrowser", TITLE, MB_ICONWARNING); return 1; }

    HANDLE mutex = CreateMutexW(NULL, FALSE, L"Local\\LiteBrowserRunning");
    int second = GetLastError() == ERROR_ALREADY_EXISTS;

    int again = !wcsncmp(args, L"--updated", 9);     /* started by the previous version right after an update */
    if (again) args += lstrlenW(args);
    if (!second && update_apply(dir)) return run_again();
    if (!second) update_clean();

    WCHAR exe[MAX_PATH], ext[MAX_PATH], ext2[MAX_PATH]; static WCHAR cmd[16000], pac[6000]; static char js[2000];
    if (!find_engine(exe)) return 1;
    seed();
    if (GetFileAttributesW(data) == INVALID_FILE_ATTRIBUTES) { MessageBoxW(NULL, L"Не могу записать в эту папку. Перенесите браузер, например, в C:\\LiteBrowser", TITLE, MB_ICONWARNING); return 1; }
    PathCombineW(ext, dir, L"app"); PathCombineW(ext2, dir, L"notes");
    if (!second) pin_notes();
    MEMORYSTATUSEX ms = { .dwLength = sizeof(ms) }; GlobalMemoryStatusEx(&ms);
    int low = ms.ullTotalPhys < 3000ull * 1024 * 1024;

    _snwprintf(cmd, 15000, L"\"%s\" --user-data-dir=\"%s\" --load-extension=\"%s,%s\" "
        L"--disable-features=DisableLoadExtensionCommandLineSwitch,Translate,OptimizationHints,MediaRouter,GlobalMediaControls,InterestFeedContentSuggestions "
        L"--no-first-run --no-default-browser-check --disable-sync --disable-background-networking --disable-breakpad --disable-quic "
        L"--disable-domain-reliability --no-pings --lang=ru --disk-cache-size=104857600%s",
        exe, data, ext, ext2, low ? L" --renderer-process-limit=3 --process-per-site" : L"");

    HANDLE job = NULL, eng = NULL; int port = 0, vport = 0; char pin[64] = "";
    if (!second && GetPrivateProfileIntW(L"main", L"YouTube", 1, ini)) {
        port = free_port();
        do vport = free_port(); while (vport && vport == port);
        if (front_key(keyf, pin)) vport = 0;
        job = CreateJobObjectW(NULL, NULL);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {0};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));
        if (port && (eng = start_engine(port, vport, job)) && wait_port(port)) {
            snprintf(js, sizeof(js),
                "function FindProxyForURL(u,h){h=h.toLowerCase();"
                "var d=['youtube.com','youtu.be','googlevideo.com','ytimg.com','ggpht.com','youtube-nocookie.com',"
                "'youtubei.googleapis.com','youtube.googleapis.com','youtubekids.com','yt.be','jnn-pa.googleapis.com','litebrowser.invalid'];"
                "if(h=='ask.litebrowser.invalid')return 'SOCKS5 127.0.0.1:%d';for(var i=0;i<d.length;i++)if(h==d[i]||dnsDomainIs(h,'.'+d[i]))return 'SOCKS5 127.0.0.1:'+(d[i]=='googlevideo.com'&&u.substring(0,6)=='https:'?%d:%d);return 'DIRECT';}", vport ? vport : port, vport ? vport : port, port);
            b64(js, pac);
            lstrcatW(cmd, L" --proxy-pac-url=data:application/x-ns-proxy-autoconfig;base64,"); lstrcatW(cmd, pac);
            /* the browser accepts our own key for the video servers, and only this key; the real servers are checked in front.c */
            if (vport) { WCHAR p[64]; MultiByteToWideChar(CP_ACP, 0, pin, -1, p, 64); lstrcatW(cmd, L" --test-type --ignore-certificate-errors-spki-list="); lstrcatW(cmd, p); }
        } else MessageBoxW(NULL, L"Помощник для YouTube не запустился (возможно, его закрыл антивирус). Браузер откроется без него.", TITLE, MB_ICONWARNING);
    }
    const WCHAR *dbg = _wgetenv(L"LB_FLAGS");
    if (dbg) { lstrcatW(cmd, L" "); lstrcatW(cmd, dbg); }
    if (again) lstrcatW(cmd, L" --restore-last-session");
    /* one web address, nothing that the engine could take for a switch */
    static WCHAR url[4100];
    if (args[0] && lstrlenW(args) < 4096) {
        lstrcpyW(url, args); StrTrimW(url, L" \"");
        if (!StrChrW(url, L'"') && !StrChrW(url, L' ') && (!StrCmpNIW(url, L"http://", 7) || !StrCmpNIW(url, L"https://", 8))) {
            lstrcatW(cmd, L" -- \""); lstrcatW(cmd, url); lstrcatW(cmd, L"\"");
        }
    }

    STARTUPINFOW si = { .cb = sizeof(si) }; PROCESS_INFORMATION pi;
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        MessageBoxW(NULL, L"Движок Supermium не запустился. Попробуйте переустановить его (для XP нужна 32-битная версия).", TITLE, MB_ICONERROR);
        if (eng) TerminateProcess(eng, 0);
        return 1;
    }
    if (second) return 0;
    /* stay while the browser is open; restart the helper if it dies */
    HWND w = NULL;
    for (;;) {
        HANDLE hs[2] = { pi.hProcess, eng };
        DWORD r = WaitForMultipleObjects(eng ? 2 : 1, hs, FALSE, INFINITE);
        if (r == WAIT_OBJECT_0 + 1) { CloseHandle(eng); Sleep(500); eng = start_engine(port, vport, job); continue; }
        do { Sleep(500); w = FindWindowExW(HWND_MESSAGE, NULL, L"Chrome_MessageWindow", data); } while (w);
        break;
    }
    if (eng) { TerminateProcess(eng, 0); WaitForSingleObject(eng, 3000); }
    int back = update_wants_restart();
    if (update_apply(dir) && back) { CloseHandle(mutex); return run_again(); }
    return 0;
}
