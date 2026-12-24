/* gt5_onegame.c -- one game per install: what a start does when another gt5 still runs on the same files.
 *
 * Two games on one hdd1 wait for each other: at its start the game deletes hdd1/cache/<title>/game*.db and tries
 * again until it is gone, which it never is while the other game has it open. That is a black window for ever, and it
 * is what a player gets who presses Play again while an old gt5.exe hangs without a window (24 Dec 2026).
 *
 * So a game holds PS3_HDD1_ROOT/gt5.lock from before its first line of game code until its process is gone, however it
 * ends. The file goes by the files the game uses, not by the program's name: another copy of the game elsewhere is no
 * second game, another gt5.exe on the same hdd1 is. In it: the process id and that process's start time, and in the second
 * line the full path of its program.
 *   Windows  open for writing with nobody else let in for writing or deleting, and deleted with its last handle.
 *   Linux    flock(); the file stays, the lock doesn't.
 *
 * A start that finds it held:
 *   - waits up to 12 s for the other one to go: a game that was just closed may still be writing a save;
 *   - Windows: another game with a window that answers is brought to the front, and this start ends (exit code 23). One
 *     in its first minute without a window is still starting: its window is waited for;
 *   - Windows: otherwise it asks "GT5 is already running and doesn't answer. End it and start again?". Yes ends that one
 *     process (its exit code is 23 too) and this start goes on; No: exit code 23;
 *   - Linux: exit code 23 with a line in the log. play.sh asks before it starts the game, where there is a terminal, and
 *     has the old one ended by gt5 --end-other.
 * WHAT IS EVER ENDED: one process, never its children, never by name or by its number alone. It is opened first (a handle;
 * a pidfd on Linux), and then its program's full path AND its start time must be those in the file: Windows gives a number
 * to the next program as soon as it is free. If either differs, nothing is ended and nothing is brought to the front.
 * A run without a window (PS3_WINDOW_NONE=1, --collect-shaders) never asks and brings nothing to the front.
 *
 * gt5.exe --alone: only this, no game: exit code 0 = nothing else runs (or no longer), 23 = the other game stays.
 * play.bat asks this way first when the file is there: the old game also holds logs\play.err, and cmd doesn't start a
 * program whose log it can't open.
 * GT5_MANY=1: several games on purpose (the test rig): nothing is asked or ended, a line in the log says so.
 *
 * It runs where gt5_cpuguard.c does, right after it: before every constructor and main(). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <wchar.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/file.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#ifndef SYS_pidfd_open               /* (older headers; the numbers are the same on every processor) */
#define SYS_pidfd_open 434
#endif
#ifndef SYS_pidfd_send_signal
#define SYS_pidfd_send_signal 424
#endif
#endif

#define GT5_ONE_EXIT 23            /* the game's own end: it has told the player (0, 20, 21, 22 are the others) */
#ifndef GT5_ONE_WAIT_MS             /* (the test has shorter ones) */
#define GT5_ONE_WAIT_MS 12000      /* a game that is closing: a save (10 s at most) and its log */
#define GT5_ONE_START_MS 60000     /* a game this young without a window is still starting */
#endif
#define GT5_ONE_PATH 1100          /* a longer one isn't written, and then nobody ends that game */
#define GT5_ONE_WORDS (64 + 3 * GT5_ONE_PATH)

#ifdef _WIN32
static HANDLE s_one_lock = INVALID_HANDLE_VALUE;      /* held until the process is gone */

static int one_env(const wchar_t* name, wchar_t* b, DWORD n)
{
    const DWORD r = GetEnvironmentVariableW(name, b, n);
    if (!r || r >= n) { b[0] = 0; return 0; }
    return 1;
}
static int one_on(const wchar_t* name)
{
    wchar_t b[8];
    return one_env(name, b, 8) && wcscmp(b, L"0") != 0;
}
static int one_lang(void)          /* English, Chinese, Spanish, Portuguese, French, Italian, German, Russian: rsx_null_backend.c's order */
{
    static const struct { const wchar_t* name; WORD windows; } k[] = {
        { L"zh", LANG_CHINESE }, { L"es", LANG_SPANISH }, { L"pt", LANG_PORTUGUESE }, { L"fr", LANG_FRENCH },
        { L"it", LANG_ITALIAN }, { L"de", LANG_GERMAN }, { L"ru", LANG_RUSSIAN } };
    wchar_t b[16];
    WORD w = 0;
    /* the menu's own, then the game's, as the F1 menu picks it; none chosen: Windows' */
    if (!one_env(L"GT5_MENU_LANG", b, 16) && !one_env(L"GT5_LAUNCHER_LANG", b, 16) && !one_env(L"PS3_LANG", b, 16))
        w = PRIMARYLANGID(GetUserDefaultUILanguage());
    for (int i = 0; i < (int)(sizeof k / sizeof k[0]); i++)
        if (w ? w == k[i].windows : _wcsnicmp(b, k[i].name, 2) == 0) return i + 1;
    return 0;
}
static const wchar_t* const s_one_ask[] = {
    L"GT5 is already running and doesn't answer. End it and start again?",
    L"GT5 已在运行，但没有响应。结束它并重新启动？",
    L"GT5 ya está en marcha y no responde. ¿Cerrarlo y empezar de nuevo?",
    L"O GT5 já está em execução e não responde. Encerrar e iniciar de novo?",
    L"GT5 est déjà lancé et ne répond pas. Le fermer et le relancer ?",
    L"GT5 è già in esecuzione e non risponde. Chiuderlo e riavviarlo?",
    L"GT5 läuft bereits und reagiert nicht. Beenden und neu starten?",
    L"GT5 уже запущена и не отвечает. Завершить её и запустить снова?" };
static const wchar_t* const s_one_stuck[] = {
    L"The old GT5 can't be ended. Restart the PC.", L"无法结束旧的 GT5。请重启电脑。",
    L"No se puede cerrar el GT5 anterior. Reinicia el PC.", L"Não foi possível encerrar o GT5 anterior. Reinicie o PC.",
    L"L'ancien GT5 ne se ferme pas. Redémarrez le PC.", L"Il vecchio GT5 non si chiude. Riavvia il PC.",
    L"Das alte GT5 lässt sich nicht beenden. Starte den PC neu.", L"Не удалось завершить старую GT5. Нужно перезагрузить ПК." };

static unsigned long long one_started(HANDLE p)       /* when a process was made, in 100 ns; 0: not known */
{
    FILETIME c, e, k, u;
    if (!GetProcessTimes(p, &c, &e, &k, &u)) return 0;
    return (unsigned long long)c.dwHighDateTime << 32 | c.dwLowDateTime;
}
static int one_program(HANDLE p, wchar_t* b, DWORD n)   /* the full path of a process's program */
{
    b[0] = 0;
    return QueryFullProcessImageNameW(p, 0, b, &n) && b[0];
}
/* 1: the file is ours now; 0: another game has it; -1: no such place, or it can't be known: start as ever. */
static int one_take(const wchar_t* path)
{
    char b[GT5_ONE_WORDS];
    wchar_t exe[GT5_ONE_PATH];
    DWORD n;
    for (int i = 0;; i++) {
        s_one_lock = CreateFileW(path, GENERIC_READ | GENERIC_WRITE | DELETE, FILE_SHARE_READ, NULL, OPEN_ALWAYS,
                                 FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, NULL);
        if (s_one_lock != INVALID_HANDLE_VALUE) break;
        if (GetLastError() == ERROR_SHARING_VIOLATION) return 0;
        if (GetLastError() != ERROR_ACCESS_DENIED || i == 10) return -1;
        Sleep(20);                                  /* on its way out: its game has gone, somebody still reads it */
    }
    SetEndOfFile(s_one_lock);
    int k = snprintf(b, 64, "%lu %llu\r\n", (unsigned long)GetCurrentProcessId(), one_started(GetCurrentProcess()));
    if (one_program(GetCurrentProcess(), exe, GT5_ONE_PATH)) {
        const int m = WideCharToMultiByte(CP_UTF8, 0, exe, -1, b + k, (int)sizeof b - k - 2, NULL, NULL);
        if (m > 0) k += m - 1, b[k++] = '\r', b[k++] = '\n';
    }
    WriteFile(s_one_lock, b, (DWORD)k, &n, NULL);
    return 1;
}
/* The game that has the file, as a handle that keeps its id its own; NULL unless its start time and its program's full
 * path are both the file's. Nothing but what this returns is ever ended or brought to the front. */
static HANDLE one_other(const wchar_t* path, DWORD* pid)
{
    char b[GT5_ONE_WORDS] = "";
    wchar_t said[GT5_ONE_PATH], is[GT5_ONE_PATH];
    DWORD n = 0;
    unsigned long id = 0;
    unsigned long long made = 0;
    const HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    ReadFile(f, b, sizeof b - 1, &n, NULL);
    CloseHandle(f);
    b[n] = 0;
    if (sscanf(b, "%lu %llu", &id, &made) != 2 || !id || !made) return NULL;
    char* const exe = strchr(b, '\n');
    if (!exe) return NULL;
    exe[1 + strcspn(exe + 1, "\r\n")] = 0;
    if (!exe[1] || !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, exe + 1, -1, said, GT5_ONE_PATH)) return NULL;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, id);
    if (!p) p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, id);      /* it can't be ended by us */
    if (!p) return NULL;
    if (one_started(p) != made || !one_program(p, is, GT5_ONE_PATH) || wcscmp(is, said) != 0) { CloseHandle(p); return NULL; }
    *pid = id;
    return p;
}
typedef struct { DWORD pid; HWND w; } one_find;
static BOOL CALLBACK one_window(HWND w, LPARAM a)
{
    one_find* const f = (one_find*)a;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != f->pid || !IsWindowVisible(w) || GetWindow(w, GW_OWNER)) return TRUE;
    f->w = w;
    return FALSE;
}
/* Its window, brought to the front when it answers within 2 s. */
static int one_front(DWORD pid)
{
    one_find f = { pid, NULL };
    DWORD_PTR r;
    EnumWindows(one_window, (LPARAM)&f);
    if (!f.w || !SendMessageTimeoutW(f.w, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 2000, &r)) return 0;
    if (IsIconic(f.w)) ShowWindowAsync(f.w, SW_RESTORE);
    SetForegroundWindow(f.w);
    return 1;
}
static int one_box(const wchar_t* text, UINT kind)
{
    return MessageBoxW(NULL, text, one_lang() == 1 ? L"GT赛车5" : L"Gran Turismo 5", kind | MB_SETFOREGROUND | MB_TOPMOST);
}
static void one_say(const char* what, DWORD pid)
{
    fprintf(stderr, "[one] another GT5 uses this install's files%s", pid ? " (process " : "");
    if (pid) fprintf(stderr, "%lu)", (unsigned long)pid);
    fprintf(stderr, ": %s\n", what);
    fflush(stderr);
}

/* 0: go on; GT5_ONE_EXIT: this start is over. */
static int one_game(int hidden)
{
    wchar_t path[1100];
    DWORD pid = 0;
    if (!one_env(L"PS3_HDD1_ROOT", path, 1000)) return 0;
    wcscat(path, L"\\gt5.lock");
    if (one_take(path) != 0) return 0;
    if (one_on(L"GT5_MANY")) {
        const HANDLE p = one_other(path, &pid);
        if (p) CloseHandle(p);
        one_say("started beside it (GT5_MANY=1). If both have the same hdd1, one waits for the other's files", pid);
        return 0;
    }
    const ULONGLONG t0 = GetTickCount64();
    for (;;) {
        const HANDLE p = one_other(path, &pid);
        const int seen = p != NULL;
        ULONGLONG age = 0;
        if (p) {
            FILETIME now;
            GetSystemTimeAsFileTime(&now);
            const unsigned long long t = (unsigned long long)now.dwHighDateTime << 32 | now.dwLowDateTime, made = one_started(p);
            if (t > made) age = (t - made) / 10000;
            CloseHandle(p);
            if (!hidden && one_front(pid)) {
                one_say("its window is in front now", pid);
                return GT5_ONE_EXIT;
            }
        }
        const ULONGLONG waited = GetTickCount64() - t0;
        if (waited >= GT5_ONE_WAIT_MS && !(seen && !hidden && age < GT5_ONE_START_MS)) break;
        Sleep(200);
        if (one_take(path) != 0) return 0;
    }
    HANDLE p = one_other(path, &pid);
    if (hidden || !p) {                             /* nobody to ask, or nobody to end: what holds the file isn't a game */
        if (p) CloseHandle(p);
        one_say(hidden ? "this run ends (GT5_MANY=1 starts it anyway)" : "but it can't be found; started anyway", pid);
        return hidden ? GT5_ONE_EXIT : 0;
    }
    one_say("it has no window that answers; the player is asked", pid);
    if (one_box(s_one_ask[one_lang()], MB_YESNO | MB_ICONQUESTION) != IDYES) {
        CloseHandle(p);
        one_say("it stays", pid);
        return GT5_ONE_EXIT;
    }
    const int ended = WaitForSingleObject(p, 0) == WAIT_OBJECT_0 || (TerminateProcess(p, GT5_ONE_EXIT) && WaitForSingleObject(p, 10000) == WAIT_OBJECT_0);
    CloseHandle(p);
    for (int i = 0; ended && i < 50; i++) {
        if (one_take(path) != 0) {
            one_say("ended; this one starts", pid);
            Sleep(300);                             /* the cmd that ran it lets go of logs\play.err */
            return 0;
        }
        Sleep(100);
    }
    one_say("it can't be ended", pid);
    one_box(s_one_stuck[one_lang()], MB_OK | MB_ICONINFORMATION);
    return GT5_ONE_EXIT;
}
static int one_run(void)
{
    const wchar_t* const cl = GetCommandLineW();
    const int alone = cl && wcsstr(cl, L" --alone") != NULL;
    if (cl && wcsstr(cl, L"--prepare-shaders")) return 0;                 /* no game: it reads nothing of hdd1 */
    const int r = one_game(one_on(L"PS3_WINDOW_NONE") || (cl && wcsstr(cl, L"--collect-shaders")));
    if (r || alone) { fflush(stderr); ExitProcess((UINT)r); }
    return 0;
}
#else
static unsigned long long one_started(long pid)      /* when a process was made, in ticks since the start of the PC; 0: not known */
{
    char p[64], b[1024];
    unsigned long long t = 0;
    snprintf(p, sizeof p, "/proc/%ld/stat", pid);
    const int f = open(p, O_RDONLY | O_CLOEXEC);
    if (f < 0) return 0;
    const ssize_t n = read(f, b, sizeof b - 1);
    close(f);
    b[n > 0 ? n : 0] = 0;
    const char* s = strrchr(b, ')');                /* its name may have blanks and brackets in it */
    if (!s || sscanf(s + 1, " %*c %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %llu", &t) != 1) return 0;
    return t;
}
static int one_program(long pid, char* b, size_t n)    /* the full path of a process's program */
{
    static const char gone[] = " (deleted)";        /* Linux's own note: an update has put a new file in its place */
    char p[64];
    snprintf(p, sizeof p, "/proc/%ld/exe", pid);
    const ssize_t k = readlink(p, b, n - 1);
    if (k <= 0 || k >= (ssize_t)n - 1) return 0;
    b[k] = 0;
    if ((size_t)k > sizeof gone - 1 && !strcmp(b + k - (sizeof gone - 1), gone)) b[k - (ssize_t)(sizeof gone - 1)] = 0;
    return b[0] == '/' && !strchr(b, '\n');
}
static int one_take(const char* path)
{
    char b[GT5_ONE_WORDS], exe[GT5_ONE_PATH];
    static int fd = -1;
    if (fd < 0) fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (fd < 0) return -1;
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) return errno == EWOULDBLOCK ? 0 : -1;
    const long me = (long)getpid();
    const int n = snprintf(b, sizeof b, "%ld %llu\n%s\n", me, one_started(me), one_program(me, exe, sizeof exe) ? exe : "");
    if (ftruncate(fd, 0) != 0 || pwrite(fd, b, (size_t)n, 0) != n) { /* the lock counts, the words are for --end-other */ }
    return 1;
}
/* What the file says: the id, and with "made" and "exe" the rest. */
static long one_other(const char* path, unsigned long long* made, char* exe)
{
    char b[GT5_ONE_WORDS];
    long pid = 0;
    unsigned long long t = 0;
    const int f = open(path, O_RDONLY | O_CLOEXEC);
    if (f < 0) return 0;
    const ssize_t n = read(f, b, sizeof b - 1);
    close(f);
    b[n > 0 ? n : 0] = 0;
    if (sscanf(b, "%ld %llu", &pid, &t) < 1) return 0;
    if (made) *made = t;
    if (exe) {
        const char* const l = strchr(b, '\n');
        const size_t k = l ? strcspn(l + 1, "\n") : 0;
        exe[0] = 0;
        if (k && k < GT5_ONE_PATH) { memcpy(exe, l + 1, k); exe[k] = 0; }
    }
    return pid;
}
/* gt5 --end-other: ends the game that has the file. The pidfd stays that one process however its number is used later. */
static int one_end(const char* path)
{
    char said[GT5_ONE_PATH], is[GT5_ONE_PATH];
    unsigned long long made = 0;
    if (one_take(path) != 0) return 0;              /* it has gone by itself */
    const long pid = one_other(path, &made, said);
    const int p = pid > 1 && made && said[0] ? (int)syscall(SYS_pidfd_open, (pid_t)pid, 0) : -1;
    if (p < 0 || one_started(pid) != made || !one_program(pid, is, sizeof is) || strcmp(is, said) != 0) {
        fprintf(stderr, "[one] process %ld isn't the game that gt5.lock names: nothing is ended\n", pid);
        if (p >= 0) close(p);
        return GT5_ONE_EXIT;
    }
    struct pollfd f = { p, POLLIN, 0 };             /* readable once it has ended */
    int gone = 0;
    if (syscall(SYS_pidfd_send_signal, p, SIGTERM, NULL, 0) == 0) gone = poll(&f, 1, 5000) == 1;
    if (!gone && syscall(SYS_pidfd_send_signal, p, SIGKILL, NULL, 0) == 0) gone = poll(&f, 1, 5000) == 1;
    close(p);
    for (int i = 0; i < 20; i++) {
        if (one_take(path) != 0) {
            fprintf(stderr, "[one] the old game (process %ld) is ended\n", pid);
            return 0;
        }
        const struct timespec t = { 0, 100000000L };
        nanosleep(&t, NULL);
    }
    fprintf(stderr, "[one] the old game (process %ld) can't be ended\n", pid);
    return GT5_ONE_EXIT;
}
static int one_run(int argc, char** argv)
{
    char path[1100];
    int alone = 0, end = 0;
    const char* const root = getenv("PS3_HDD1_ROOT");
    const char* const many = getenv("GT5_MANY");
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--prepare-shaders")) return 0;
        if (!strcmp(argv[i], "--alone")) alone = 1;
        if (!strcmp(argv[i], "--end-other")) alone = end = 1;
    }
    int r = 0;
    if (root && *root && snprintf(path, sizeof path, "%s/gt5.lock", root) < (int)sizeof path) {
        int got = end ? 1 : one_take(path);
        if (end) {
            r = one_end(path);
        } else if (got == 0 && many && *many && strcmp(many, "0") != 0) {
            fprintf(stderr, "[one] another GT5 uses this install's files (process %ld): started beside it (GT5_MANY=1). If both have "
                            "the same hdd1, one waits for the other's files\n", one_other(path, NULL, NULL));
        } else {
            for (int i = 0; got == 0 && i < GT5_ONE_WAIT_MS / 200; i++) {
                const struct timespec t = { 0, 200000000L };
                nanosleep(&t, NULL);
                got = one_take(path);
            }
            if (got == 0) {
                fprintf(stderr, "[one] another GT5 uses this install's files (process %ld): this run ends (GT5_MANY=1 starts it anyway)\n",
                        one_other(path, NULL, NULL));
                r = GT5_ONE_EXIT;
            }
        }
    }
    if (r || alone) { fflush(stderr); _exit(r); }
    return 0;
}
#endif

#if defined(_WIN32)
/* after gt5_cpuguard.c's .CRT$XIY and before .CRT$XIZ, so before every .CRT$XC* constructor */
#pragma section(".CRT$XIYb", long, read)
__declspec(allocate(".CRT$XIYb")) __attribute__((used)) int (*const gt5_one_game_hook)(void) = one_run;
#else
__attribute__((constructor(102), used)) static void gt5_one_game_ctor(int argc, char** argv) { (void)one_run(argc, argv); }
#endif
