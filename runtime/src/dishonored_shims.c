/*
 * dishonored_shims.c - Clean-room Win32 shims for Dishonored (UE3 Win32):
 *   - steam_api.dll (offline clean-room Steamworks SDK + local Saves/ RemoteStorage)
 *   - libcurl.dll (offline stub)
 *   - msvcp90.dll (9 std::wcerr / _Mutex imports)
 *   - cudart32_30_9.dll (cudaErrorNoDevice -> clean PhysX CPU fallback)
 *   - powrprof.dll, faultrep.dll, dbghelp.dll extras
 */
#define _GNU_SOURCE
#include "tmrt.h"
#include "ac_jit.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

/* ---------------------------------------------------------------- helpers */
static uint32_t make_vtable_obj(const char *iface, const char *const *names, const tm_shim_fn *fns, int count) {
    uint32_t vt = tm_galloc((uint32_t)count * 4u);
    uint32_t obj = tm_galloc(16);
    for (int i = 0; i < count; i++) {
        tm_shim_def d = { iface, names[i], fns[i] };
        tm_register_shims(&d, 1);
        wr32(vt + (uint32_t)i * 4u, tm_import_va(iface, names[i], 0));
    }
    wr32(obj, vt);
    return obj;
}

/* ---------------------------------------------------------------- MSVCP90.dll */
static uint32_t g_wcerr_va = 0;
static void shim_msvcp90_ret0_this(void) { RET(0, 0); }
static void shim_msvcp90_ret_this0(void) { RET(g_ecx, 0); }
static void shim_msvcp90_setstate(void)  { RET(0, 2); }
static void shim_msvcp90_sputn(void)     { RET(ARG(1), 2); }
static void shim_msvcp90_sputc(void)     { RET(ARG(0), 1); }
static void shim_msvcp90_uncaught(void)  { RETC(0); }

/* ---------------------------------------------------------------- libcurl.dll */
static void shim_curl_ret0(void)   { RETC(0); }
static void shim_curl_init(void)   { RETC(0x6C000001u); }
static void shim_curl_perform(void){ RETC(7); /* CURLE_COULDNT_CONNECT */ }
static void shim_curl_slist(void)  { RETC(ARG(0) ? ARG(0) : 0x6C000002u); }

/* ---------------------------------------------------------------- POWRPROF / faultrep / dbghelp */
static void shim_CallNtPowerInformation(void) {
    uint32_t out_buf = ARG(3), out_len = ARG(4);
    if (out_buf && out_len) memset(G2H(out_buf), 0, out_len);
    RET(0, 5); /* STATUS_SUCCESS */
}
static void shim_ReportFault(void) { RET(0, 2); }
static void shim_dbg_ret0_0(void) { RET(0, 0); }
static void shim_dbg_ret0_1(void) { RET(0, 1); }
static void shim_dbg_ret0_2(void) { RET(0, 2); }
static void shim_dbg_ret0_3(void) { RET(0, 3); }
static void shim_dbg_ret0_4(void) { RET(0, 4); }
static void shim_dbg_ret0_5(void) { RET(0, 5); }
static void shim_dbg_ret0_7(void) { RET(0, 7); }
static void shim_dbg_ret0_9(void) { RET(0, 9); }
static void shim_dbg_ret1_1(void) { RET(1, 1); }
static void shim_dbg_ret1_2(void) { RET(1, 2); }
static void shim_dbg_ret1_3(void) { RET(1, 3); }
static void shim_dbg_ret1_4(void) { RET(1, 4); }
static void shim_dbg_ret1_5(void) { RET(1, 5); }
static void shim_dbg_ret1_10(void){ RET(1, 10); }

/* ---------------------------------------------------------------- cudart32_30_9.dll (__stdcall, CPU PhysX fallback) */
/* All cudart32_30_9.dll exports use __stdcall (CUDARTAPI) on Win32! */
static void shim_cuda_nodev_0(void) { RET(38, 0); }
static void shim_cuda_nodev_1(void) { RET(38, 1); }
static void shim_cuda_nodev_2(void) { RET(38, 2); }
static void shim_cuda_nodev_3(void) { RET(38, 3); }
static void shim_cuda_nodev_4(void) { RET(38, 4); }
static void shim_cuda_nodev_5(void) { RET(38, 5); }
static void shim_cuda_nodev_6(void) { RET(38, 6); }
static void shim_cuda_nodev_8(void) { RET(38, 8); }
static void shim_cuda_ret0_1(void)  { RET(0, 1); }
static void shim_cuda_ret0_2(void)  { RET(0, 2); }
static void shim_cuda_create_channel_desc(void) {
    uint32_t sret = ARG(0);
    if (sret) {
        wr32(sret + 0,  ARG(1));
        wr32(sret + 4,  ARG(2));
        wr32(sret + 8,  ARG(3));
        wr32(sret + 12, ARG(4));
        wr32(sret + 16, ARG(5));
    }
    RET(sret, 6);
}
static void shim_cuda_ret0_7(void)  { RET(0, 7); }
static void shim_cuda_ret0_8(void)  { RET(0, 8); }
static void shim_cuda_ret0_10(void) { RET(0, 10); }
static void shim_cuda_errstr(void)  {
    static uint32_t s = 0;
    if (!s) s = tm_gstrdup("no CUDA-capable device is detected");
    RET(s, 1);
}
static void shim_cuda_reg_fatbin(void) {
    static uint32_t h = 0;
    if (!h) { h = tm_galloc(16); memset(G2H(h), 0, 16); }
    RET(h, 1);
}

/* ---------------------------------------------------------------- Dishonored Win32 / D3DPERF / GDI / USER32 / ADVAPI32 / OLE32 extras */
static void shim_D3DPERF_BeginEvent(void) { RET(0, 2); }
static void shim_D3DPERF_EndEvent(void)   { RET(0, 0); }
static void shim_D3DPERF_SetOptions(void) { RET(0, 1); }
static void shim_wsock_gethostbyaddr(void){ RET(0, 3); }

static uint32_t g_next_mutex_h = 0x55200001u;
static void shim_CreateMutexW(void)       { RET(g_next_mutex_h++, 3); }
static void shim_CreateProcessW(void)     { RET(0, 10); }
static void shim_GetTempPathW(void) {
    uint32_t cap = ARG(0), buf = ARG(1);
    const char *p = "C:\\Temp\\";
    uint32_t n = (uint32_t)strlen(p);
    if (buf && cap > n) {
        for (uint32_t i = 0; i <= n; i++) wr16(buf + i * 2u, (uint16_t)(unsigned char)p[i]);
    }
    RET(n, 2);
}
static void shim_GetComputerNameW(void) {
    uint32_t buf = ARG(0), plen = ARG(1);
    const char *nm = "ANDROID";
    uint32_t n = (uint32_t)strlen(nm);
    if (buf && plen && rd32(plen) > n) {
        for (uint32_t i = 0; i <= n; i++) wr16(buf + i * 2u, (uint16_t)(unsigned char)nm[i]);
        wr32(plen, n);
        RET(1, 2);
    }
    if (plen) wr32(plen, n + 1);
    RET(0, 2);
}
static void shim_FormatMessageW(void) {
    uint32_t flags = ARG(0), buf = ARG(4), sz = ARG(5);
    const char *msg = "Error";
    if (flags & 0x0100u) { /* FORMAT_MESSAGE_ALLOCATE_BUFFER */
        uint32_t s = tm_gwstrdup_utf8(msg);
        if (buf) wr32(buf, s);
        RET(5, 7);
    }
    if (buf && sz > 5) {
        for (uint32_t i = 0; i <= 5; i++) wr16(buf + i * 2u, (uint16_t)(unsigned char)msg[i]);
        RET(5, 7);
    }
    RET(0, 7);
}
static void shim_RtlCaptureContext(void) {
    uint32_t ctx = ARG(0);
    if (ctx) memset(G2H(ctx), 0, 0x2CC);
    RET(0, 1);
}
static void shim_CreateFileMappingA(void) { RET(0, 6); }
static void shim_HeapWalk(void) { RET(0, 2); }
static void shim_GetConsoleScreenBufferInfo(void) {
    uint32_t out = ARG(1);
    if (out) {
        memset(G2H(out), 0, 22);
        wr16(out + 0, 80); wr16(out + 2, 25);
        wr16(out + 14, 79); wr16(out + 16, 24);
        wr16(out + 18, 80); wr16(out + 20, 25);
    }
    RET(1, 2);
}

/* USER32 extras */
static uint32_t g_capture_hwnd = 0;
uint32_t tm_call_wndproc(uint32_t proc, uint32_t hwnd, uint32_t msg, uint32_t wp, uint32_t lp);
static void shim_CallWindowProcW(void) {
    uint32_t fn = ARG(0), hwnd = ARG(1), msg = ARG(2), wp = ARG(3), lp = ARG(4);
    uint32_t r = (fn && fn != 0xFFFF0000u) ? tm_call_wndproc(fn, hwnd, msg, wp, lp) : 0;
    RET(r, 5);
}
static void shim_SetActiveWindow(void)  { RET(ARG(0), 1); }
static void shim_GetCapture(void)       { RET(g_capture_hwnd, 0); }
static void shim_SetCapture(void)       { uint32_t prev = g_capture_hwnd; g_capture_hwnd = ARG(0); RET(prev, 1); }
static void shim_ReleaseCapture(void)   { g_capture_hwnd = 0; RET(1, 0); }
static void shim_GetClipCursor(void) {
    uint32_t r = ARG(0);
    if (r) { wr32(r, 0); wr32(r + 4, 0); wr32(r + 8, 1280); wr32(r + 12, 720); }
    RET(1, 1);
}
static void shim_MapWindowPoints(void)  { RET(0, 4); }
static void shim_LoadKeyboardLayoutW(void) { RET(0x04090409u, 2); }
static void shim_MapVirtualKeyW(void)   { RET(ARG(0), 2); }
static void shim_MapVirtualKeyExW(void) { RET(ARG(0), 3); }
static void shim_GetMessageW(void)      {
    uint32_t msg = ARG(0);
    if (msg) memset(G2H(msg), 0, 28);
    RET(0, 4);
}
static void shim_GetWindowPlacement(void) {
    uint32_t wp = ARG(1);
    if (wp) {
        memset(G2H(wp), 0, 44);
        wr32(wp + 0, 44);
        wr32(wp + 8, 1); /* SW_SHOWNORMAL */
        wr32(wp + 36, 1280); wr32(wp + 40, 720);
    }
    RET(1, 2);
}

/* GDI32 extras */
static void shim_GetObjectW(void) {
    uint32_t sz = ARG(1), buf = ARG(2);
    if (buf && sz) memset(G2H(buf), 0, sz);
    RET(sz, 3);
}
static void shim_CreateFontIndirectW(void) { RET(0x77100001u, 1); }
static void shim_GetTextExtentPoint32W(void) {
    uint32_t len = ARG(2), psz = ARG(3);
    if (psz) { wr32(psz, len * 8u); wr32(psz + 4, 16u); }
    RET(1, 4);
}

/* ADVAPI32 extras (return ERROR_SUCCESS or ERROR_FILE_NOT_FOUND cleanly) */
static void shim_RegCreateKeyExW(void) {
    uint32_t out_hk = ARG(7), out_disp = ARG(8);
    if (out_hk) wr32(out_hk, 0x55300001u);
    if (out_disp) wr32(out_disp, 1);
    RET(0, 9);
}
static void shim_RegSetValueExW(void)  { RET(0, 6); }
static void shim_RegDeleteValueW(void) { RET(0, 2); }
static void shim_RegQueryInfoKeyW(void){
    if (ARG(4)) wr32(ARG(4), 0);
    if (ARG(7)) wr32(ARG(7), 0);
    RET(0, 12);
}

/* OLE32 StringFromGUID2 */
static void shim_StringFromGUID2(void) {
    uint32_t gva = ARG(0), buf = ARG(1), cch = ARG(2);
    if (!gva || !buf || cch < 39) RET(0, 3);
    const uint8_t *g = (const uint8_t *)G2H(gva);
    uint32_t d1 = rd32(gva);
    uint16_t d2 = rd16(gva + 4), d3 = rd16(gva + 6);
    char s[48];
    snprintf(s, sizeof s, "{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
             d1, d2, d3, g[8], g[9], g[10], g[11], g[12], g[13], g[14], g[15]);
    for (uint32_t i = 0; i <= 38; i++) wr16(buf + i * 2u, (uint16_t)(unsigned char)s[i]);
    RET(39, 3);
}

/* ---------------------------------------------------------------- steam_api.dll (clean-room offline) */
/* Saves live under $DISHONORED_SAVES_DIR or <g_user_dir>/Saves */
static void steam_saves_dir(char *out, size_t cap) {
    const char *env = getenv("DISHONORED_SAVES_DIR");
    if (env && *env) snprintf(out, cap, "%s", env);
    else snprintf(out, cap, "%s/Saves", g_user_dir);
    mkdir(out, 0755);
}
static void steam_save_path(const char *rel, char *out, size_t cap) {
    char dir[1024]; steam_saves_dir(dir, sizeof dir);
    /* sanitize path separators */
    char clean[512]; size_t j = 0;
    for (size_t i = 0; rel && rel[i] && j + 1 < sizeof clean; i++) {
        char c = rel[i];
        if (c == '\\') c = '/';
        if (c == '.' && rel[i + 1] == '.') continue;
        clean[j++] = c;
    }
    clean[j] = 0;
    snprintf(out, cap, "%s/%s", dir, clean);
    /* create parent dirs */
    for (char *p = out + strlen(dir) + 1; *p; p++) {
        if (*p == '/') { *p = 0; mkdir(out, 0755); *p = '/'; }
    }
}

/* Generic __thiscall returners for Steam interfaces (x86-32 MSVC __thiscall: callee cleans N stack args) */
static void st_this_0_0(void) { RET(0, 0); }
static void st_this_1_0(void) { RET(1, 0); }
static void st_this_0_1(void) { RET(0, 1); }
static void st_this_1_1(void) { RET(1, 1); }
static void st_this_0_2(void) { RET(0, 2); }
static void st_this_1_2(void) { RET(1, 2); }
static void st_this_0_3(void) { RET(0, 3); }
static void st_this_1_3(void) { RET(1, 3); }
static void st_this_0_4(void) { RET(0, 4); }
static void st_this_0_5(void) { RET(0, 5); }
static void st_this_0_6(void) { RET(0, 6); }
static void st_this_str_en(void) {
    static uint32_t s = 0;
    if (!s) {
        const char *lang = getenv("DISHONORED_LANG");
        s = tm_gstrdup((lang && *lang) ? lang : "english");
    }
    RET(s, 0);
}
static void st_this_player(void) {
    static uint32_t s = 0;
    if (!s) s = tm_gstrdup("Corvo");
    RET(s, 0);
}
static void st_this_player_2(void) {
    static uint32_t s = 0;
    if (!s) s = tm_gstrdup("Corvo");
    RET(s, 2);
}
static void st_this_empty(void) {
    static uint32_t s = 0;
    if (!s) s = tm_gstrdup("");
    RET(s, 0);
}
static void st_this_empty_2(void) {
    static uint32_t s = 0;
    if (!s) s = tm_gstrdup("");
    RET(s, 2);
}
static void st_this_u64_0_1(void) { g_edx = 0; RET(0, 1); }
static void st_this_steamid_sret(void) {
    /* CSteamID GetSteamID() on MSVC x86 returns 8-byte struct via hidden sret pointer at ARG(0)! */
    uint32_t out = ARG(0);
    if (out) { wr32(out, 0x00000001u); wr32(out + 4, 0x01100001u); }
    RET(out, 1);
}
static void st_this_steamid_sret2(void) {
    uint32_t out = ARG(0);
    if (out) { wr32(out, 0); wr32(out + 4, 0); }
    RET(out, 2);
}
static void st_this_steamid_sret3(void) {
    uint32_t out = ARG(0);
    if (out) { wr32(out, 0); wr32(out + 4, 0); }
    RET(out, 3);
}
static void st_this_appid(void) { RET(205100u, 0); } /* Dishonored Steam AppID */
static void st_this_country(void) {
    static uint32_t s = 0;
    if (!s) s = tm_gstrdup("US");
    RET(s, 0);
}

/* bool GetUserDataFolder(char *buf, int cub): before it writes a saved game, Dishonored asks for this
 * folder to check the free space of its drive (GetDiskFreeSpaceExW). "false" made it give up without a
 * word: nothing was ever saved, neither from the menu nor with the quick save. */
static void st_user_GetUserDataFolder(void) {
    static const char dir[] = "C:\\Users\\Player\\Documents\\My Games\\Dishonored";
    uint32_t buf = ARG(0), cub = ARG(1);
    if (!buf || cub < sizeof dir) RET(0, 2);
    memcpy(G2H(buf), dir, sizeof dir);
    RET(1, 2);
}

/* Saved games completely written so far: the app shows a message. */
static int g_saves_written;
int tm_saves_written(void) { return __atomic_load_n(&g_saves_written, __ATOMIC_RELAXED); }

extern int tm_machine_held(void);
extern int tm_parallel_jit_enabled(void);

/* ISteamRemoteStorage (SDK ~v1.20 / ISteamRemoteStorage008 used by 2012 Dishonored) */
static void st_rs_FileWrite(void) {
    const char *name = ARGS(0); uint32_t data = ARG(1), len = ARG(2);
    if (!name || !data) RET(0, 3);
    char p[1400]; steam_save_path(name, p, sizeof p);
    /* The old file stays until the new one is complete. A name with a leading dot: the list of the
     * saved games (GetFileCount, GetFileNameAndSize) leaves those out. */
    char *base = strrchr(p, '/') + 1;
    char t[1410]; snprintf(t, sizeof t, "%.*s.%s.tmp", (int)(base - p), p, base);
    /* the game goes on while the storage works */
    int held = tm_parallel_jit_enabled() && tm_machine_held(), ok = 0;
    if (held) tm_machine_unlock();
    FILE *f = fopen(t, "wb");
    if (f) {
        ok = fwrite(G2H(data), 1, len, f) == len && fflush(f) == 0 && fsync(fileno(f)) == 0;
        ok = (fclose(f) == 0) && ok && rename(t, p) == 0;
        if (!ok) unlink(t);
        else {
            /* Some Android storage keeps the time of an earlier file of this name. The game reads it
             * (GetFileTimestamp), so it is set here, with a value and not UTIME_NOW. */
            struct timespec ts[2];
            clock_gettime(CLOCK_REALTIME, &ts[0]); ts[1] = ts[0];
            if (utimensat(AT_FDCWD, p, ts, 0) != 0) TM_INFO("save time of '%s' not set (errno %d)", name, errno);
        }
    }
    if (held) tm_machine_lock();
    size_t n = strlen(base);
    /* the options are a .sav too, but not a saved game */
    if (ok && n > 4 && !strcasecmp(base + n - 4, ".sav") && strcasecmp(base, "OPTIONS.sav")) __atomic_fetch_add(&g_saves_written, 1, __ATOMIC_RELAXED);
    TM_INFO("SteamRemoteStorage::FileWrite('%s', %u) -> %s", name, len, ok ? "ok" : "FAILED");
    RET(ok ? 1u : 0u, 3);
}
static void st_rs_FileRead(void) {
    const char *name = ARGS(0); uint32_t data = ARG(1), len = ARG(2);
    if (!name || !data) RET(0, 3);
    char p[1400]; steam_save_path(name, p, sizeof p);
    FILE *f = fopen(p, "rb");
    if (!f) RET(0, 3);
    size_t r = fread(G2H(data), 1, len, f);
    fclose(f);
    RET((uint32_t)r, 3);
}
static void st_rs_FileForget(void) { RET(1, 1); }
static void st_rs_FileDelete(void) {
    const char *name = ARGS(0);
    if (!name) RET(0, 1);
    char p[1400]; steam_save_path(name, p, sizeof p);
    RET(unlink(p) == 0 ? 1u : 0u, 1);
}
static void st_rs_FileExists(void) {
    const char *name = ARGS(0);
    if (!name) RET(0, 1);
    char p[1400]; steam_save_path(name, p, sizeof p);
    struct stat st;
    RET(stat(p, &st) == 0 ? 1u : 0u, 1);
}
static void st_rs_GetFileSize(void) {
    const char *name = ARGS(0);
    if (!name) RET(0, 1);
    char p[1400]; steam_save_path(name, p, sizeof p);
    struct stat st;
    RET(stat(p, &st) == 0 ? (uint32_t)st.st_size : 0u, 1);
}
static void st_rs_GetFileTimestamp(void) {
    const char *name = ARGS(0);
    if (!name) { g_eax = 0; g_edx = 0; RET(0, 1); }
    char p[1400]; steam_save_path(name, p, sizeof p);
    struct stat st;
    int64_t ts = (stat(p, &st) == 0) ? (int64_t)st.st_mtime : 0;
    g_edx = (uint32_t)((uint64_t)ts >> 32);
    RET((uint32_t)ts, 1);
}
static void st_rs_GetFileCount(void) {
    char dir[1024]; steam_saves_dir(dir, sizeof dir);
    DIR *d = opendir(dir);
    uint32_t cnt = 0;
    if (d) {
        struct dirent *de;
        while ((de = readdir(d))) {
            if (de->d_name[0] == '.') continue;
            cnt++;
        }
        closedir(d);
    }
    RET(cnt, 0);
}
static void st_rs_GetFileNameAndSize(void) {
    static uint32_t s_name_buf = 0;
    if (!s_name_buf) s_name_buf = tm_galloc(512);
    int idx = (int)ARG(0); uint32_t psz = ARG(1);
    char dir[1024]; steam_saves_dir(dir, sizeof dir);
    DIR *d = opendir(dir);
    int cur = 0;
    wr8(s_name_buf, 0);
    if (psz) wr32(psz, 0);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d))) {
            if (de->d_name[0] == '.') continue;
            if (cur == idx) {
                snprintf((char *)G2H(s_name_buf), 512, "%s", de->d_name);
                if (psz) {
                    char full[1400]; snprintf(full, sizeof full, "%s/%s", dir, de->d_name);
                    struct stat st;
                    wr32(psz, stat(full, &st) == 0 ? (uint32_t)st.st_size : 0u);
                }
                break;
            }
            cur++;
        }
        closedir(d);
    }
    RET(s_name_buf, 2);
}
static void st_rs_GetQuota(void) {
    if (ARG(0)) wr32(ARG(0), 100u * 1024u * 1024u);
    if (ARG(1)) wr32(ARG(1), 99u * 1024u * 1024u);
    RET(1, 2);
}
static void st_rs_FileShare(void) { g_edx = 0; RET(0, 1); }

/* ISteamUserStats: track simple offline stats/achievements cleanly */
static void st_us_GetStat(void) { if (ARG(1)) wr32(ARG(1), 0); RET(1, 2); }
static void st_us_GetAch(void)  { if (ARG(1)) wr8(ARG(1), 0); RET(1, 2); }

/* Catch-all Steam vtable slot logger (so if Dishonored calls an unexpected vtable slot we see exact index!) */
static uint32_t g_steam_user = 0, g_steam_apps = 0, g_steam_friends = 0, g_steam_stats = 0;
static uint32_t g_steam_utils = 0, g_steam_rs = 0, g_steam_mm = 0, g_steam_net = 0, g_steam_mms = 0, g_steam_gs = 0;

/* ---------------------------------------------------------------- size of the subtitles
 * AC_SUBTITLE_SCALE=<50..250> (percent, 100 = as made): the HUD movie is laid out for a television, its
 * 24-unit font (of 720) is small on a phone. The clip that shows the subtitles is anchored at the bottom
 * centre of the picture, so a larger _xscale/_yscale makes it grow upwards and to both sides.
 * The function below is the game's own "show this subtitle" of the HUD: the size is set right before it
 * runs, on the thread and at the moment the game itself talks to the movie. Addresses of the Steam/GOG
 * executable, used only when the code found there is the expected one. */
#define HUD_SET_SUBTITLE  0x00B99690u   /* void __thiscall (text, id) */
#define GFX_SET_MEMBER    0x00DA6290u   /* bool __thiscall (data, name, GFxValue *, isDisplayObj) */
#define GFX_GET_MEMBER    0x00DA9470u
#ifdef AC_LAZY_JIT
static int g_sub_scale = 100;
static int gfx_number(uint32_t fn, uint32_t clip, uint32_t name, double *v) {
    static uint32_t val;                                  /* GFxValue: interface, type (3 = number), double */
    if (!val) val = tm_galloc(32);
    wr32(val, 0); wr32(val + 4, fn == GFX_SET_MEMBER ? 3u : 0u); memcpy(G2H(val + 8), v, 8);
    uint32_t ok = tm_call_guest_this(fn, rd32(clip), 4, rd32(clip + 8), name, val, 1u) & 0xFFu;
    memcpy(v, G2H(val + 8), 8);
    return ok && rd32(val + 4) == 3u;
}
static void scale_subtitles(uint32_t hud) {
    static uint32_t names[2]; static int logged;
    uint32_t p = hud ? rd32(hud + 0x200) : 0;
    if (!p) return;
    uint32_t clip = p + 0x1D0;                            /* the GFxValue of the subtitle clip */
    if (!rd32(clip) || (rd32(clip + 4) & 0x8Fu) != 8u || !rd32(clip + 8)) return;
    if (!names[0]) { names[0] = tm_gstrdup("_xscale"); names[1] = tm_gstrdup("_yscale"); }
    double was[2] = { 0, 0 }, now[2] = { 0, 0 };
    for (int i = 0; i < 2; i++) {
        if (!gfx_number(GFX_GET_MEMBER, clip, names[i], &was[i])) was[i] = -1;
        if (was[i] > g_sub_scale - 0.5 && was[i] < g_sub_scale + 0.5) { now[i] = was[i]; continue; }
        double want = g_sub_scale;
        gfx_number(GFX_SET_MEMBER, clip, names[i], &want);
        if (!gfx_number(GFX_GET_MEMBER, clip, names[i], &now[i])) now[i] = -1;
    }
    if (logged < 4) { logged++; TM_INFO("subtitles: scale %.0f x %.0f -> %.0f x %.0f", was[0], was[1], now[0], now[1]); }
}
static void hud_set_subtitle(void) {
    uint32_t hud = g_ecx, text = ARG(0), id = ARG(1);
    int held = tm_parallel_jit_enabled() && tm_machine_held();
    if (held) tm_machine_unlock();                        /* game code runs outside the machine lock */
    if (g_sub_scale != 100) scale_subtitles(hud);
    /* the function itself, past this replacement */
    uint32_t esp = g_esp, ebp = g_ebp, ebx = g_ebx, esi = g_esi, edi = g_edi, fn = g_cur_func;
    g_esp -= 4; wr32(g_esp, id);
    g_esp -= 4; wr32(g_esp, text);
    g_esp -= 4; wr32(g_esp, RECOMP_RETADDR);
    g_ecx = hud;
    if (ac_jit_is_eh_va(HUD_SET_SUBTITLE)) tm_eh_wrap_jit(HUD_SET_SUBTITLE, RECOMP_RETADDR);
    else ac_jit_run_unwrapped(RECOMP_CPU_GLOBAL, (uintptr_t)g_mem_base, HUD_SET_SUBTITLE, RECOMP_RETADDR);
    uint32_t r = g_eax;
    g_esp = esp; g_ebp = ebp; g_ebx = ebx; g_esi = esi; g_edi = edi; g_cur_func = fn;
    if (held && !tm_machine_held()) tm_machine_lock();
    RET(r, 2);
}
static void subtitles_install(void) {
    static const struct { uint32_t va; uint8_t code[9]; } sig[3] = {
        { HUD_SET_SUBTITLE, { 0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68, 0x3B, 0x13, 0xF6 } },
        { GFX_SET_MEMBER,   { 0x83, 0xEC, 0x10, 0x80, 0x7C, 0x24, 0x20, 0x00, 0x55 } },
        { GFX_GET_MEMBER,   { 0x83, 0xEC, 0x10, 0x80, 0x7C, 0x24, 0x20, 0x00, 0x55 } },
    };
    const char *e = getenv("AC_SUBTITLE_SCALE");
    int n = e ? atoi(e) : 0;
    if (n) g_sub_scale = n < 50 ? 50 : n > 250 ? 250 : n;
    for (int i = 0; i < 3; i++)
        if (memcmp(G2H(sig[i].va), sig[i].code, sizeof sig[i].code)) {
            TM_WARN("subtitles: another executable (%08X), size left alone", sig[i].va);
            return;
        }
    /* also at 100 %, so that the translated code kept on disk never calls the function around it */
    tm_add_override(HUD_SET_SUBTITLE, hud_set_subtitle);
    TM_INFO("subtitles: %d %%", g_sub_scale);
}
#else
static void subtitles_install(void) { }
#endif

static void init_steam_objects(void) {
    if (g_steam_user) return;
    subtitles_install();
    /* ISteamUser (ISteamUser016, ~24 slots) */
    {
        const char *ns[24]; tm_shim_fn fs[24];
        for (int i = 0; i < 24; i++) { ns[i] = "stub"; fs[i] = st_this_0_0; }
        static const char *u_names[24] = {
            "GetHSteamUser","BLoggedOn","GetSteamID","InitiateGameConnection","TerminateGameConnection",
            "TrackAppUsageEvent","GetUserDataFolder","StartVoiceRecording","StopVoiceRecording",
            "GetAvailableVoice","GetVoice","DecompressVoice","GetVoiceOptimalSampleRate","GetAuthSessionTicket",
            "BeginAuthSession","EndAuthSession","CancelAuthTicket","UserHasLicenseForApp","BIsBehindNAT",
            "AdvertiseGame","RequestEncryptedAppTicket","GetEncryptedAppTicket","u22","u23"
        };
        memcpy(ns, u_names, sizeof ns);
        fs[0] = st_this_1_0;          /* GetHSteamUser -> 1 */
        fs[1] = st_this_1_0;          /* BLoggedOn -> true */
        fs[2] = st_this_steamid_sret; /* GetSteamID (sret) */
        fs[6] = st_user_GetUserDataFolder;
        fs[17] = st_this_0_2;         /* UserHasLicenseForApp -> k_EUserHasLicenseResultHasLicense (0) */
        g_steam_user = make_vtable_obj("steam.user", ns, fs, 24);
    }
    /* ISteamApps (ISteamApps005, ~24 slots) */
    {
        static const char *a_names[24] = {
            "BIsSubscribed","BIsLowViolence","BIsCybercafe","BIsVACBanned","GetCurrentGameLanguage",
            "GetAvailableGameLanguages","BIsSubscribedApp","BIsDlcInstalled","GetEarliestPurchaseUnixTime",
            "BIsSubscribedFromFreeWeekend","GetDLCCount","BGetDLCDataByIndex","InstallDLC","UninstallDLC",
            "RequestAppProofOfPurchaseKey","GetCurrentBetaName","MarkContentCorrupt","GetInstalledDepots",
            "GetAppInstallDir","BIsAppInstalled","a20","a21","a22","a23"
        };
        tm_shim_fn fs[24];
        for (int i = 0; i < 24; i++) fs[i] = st_this_0_0;
        fs[0] = st_this_1_0;      /* BIsSubscribed -> true */
        fs[4] = st_this_str_en;   /* GetCurrentGameLanguage */
        fs[5] = st_this_str_en;   /* GetAvailableGameLanguages */
        fs[6] = st_this_1_1;      /* BIsSubscribedApp(appID) -> true */
        fs[7] = st_this_0_1;      /* BIsDlcInstalled(appID) -> false (unless DLC files present) */
        fs[8] = st_this_0_1;      /* GetEarliestPurchaseUnixTime */
        fs[10] = st_this_0_0;     /* GetDLCCount -> 0 */
        fs[11] = st_this_0_5;     /* BGetDLCDataByIndex */
        fs[12] = st_this_0_1;     /* InstallDLC */
        fs[13] = st_this_0_1;     /* UninstallDLC */
        fs[19] = st_this_1_1;     /* BIsAppInstalled */
        g_steam_apps = make_vtable_obj("steam.apps", a_names, fs, 24);
    }
    /* ISteamFriends (ISteamFriends013, 64 slots) */
    {
        static char f_buf[64][16];
        const char *ns[64]; tm_shim_fn fs[64];
        for (int i = 0; i < 64; i++) { snprintf(f_buf[i], 16, "f%d", i); ns[i] = f_buf[i]; fs[i] = st_this_0_0; }
        fs[0]  = st_this_player;        /* GetPersonaName() */
        fs[1]  = st_this_0_1;           /* SetPersonaName(name) */
        fs[2]  = st_this_1_0;           /* GetPersonaState() -> Online */
        fs[3]  = st_this_0_1;           /* GetFriendCount(flags) -> 0 */
        fs[4]  = st_this_steamid_sret3; /* GetFriendByIndex(sret, idx, flags) */
        fs[5]  = st_this_0_2;           /* GetFriendRelationship(steamID64) */
        fs[6]  = st_this_0_2;           /* GetFriendPersonaState(steamID64) */
        fs[7]  = st_this_player_2;      /* GetFriendPersonaName(steamID64) */
        fs[11] = st_this_0_0;           /* GetCoplayFriendCount() -> 0 */
        fs[12] = st_this_steamid_sret2; /* GetCoplayFriend(sret, idx) */
        fs[13] = st_this_empty_2;       /* slot 13 (0x34): returns const char* */
        fs[14] = st_this_0_2;           /* slot 14 (0x38) */
        fs[21] = st_this_0_1;           /* ActivateGameOverlay(dialog) */
        fs[22] = st_this_0_3;           /* ActivateGameOverlayToUser(dialog, steamID64) */
        fs[23] = st_this_0_1;           /* ActivateGameOverlayToWebPage(url) */
        fs[24] = st_this_0_1;           /* ActivateGameOverlayToStore(appID) */
        fs[27] = st_this_0_2;           /* GetSmallFriendAvatar(steamID64) */
        fs[28] = st_this_0_2;           /* GetMediumFriendAvatar(steamID64) */
        fs[29] = st_this_0_2;           /* GetLargeFriendAvatar(steamID64) */
        fs[36] = st_this_1_2;           /* SetRichPresence(key, val) (0x90) */
        fs[37] = st_this_0_0;           /* ClearRichPresence() */
        g_steam_friends = make_vtable_obj("steam.friends", ns, fs, 64);
    }
    /* ISteamUserStats (ISteamUserStats011, 40 slots) */
    {
        static char s_buf[40][16];
        const char *ns[40]; tm_shim_fn fs[40];
        for (int i = 0; i < 40; i++) { snprintf(s_buf[i], 16, "s%d", i); ns[i] = s_buf[i]; fs[i] = st_this_0_0; }
        fs[0]  = st_this_1_0;     /* RequestCurrentStats -> true */
        fs[1]  = st_us_GetStat;   /* GetStat(name, int*) */
        fs[2]  = st_us_GetStat;   /* GetStat(name, float*) */
        fs[3]  = st_this_1_2;     /* SetStat(name, int) */
        fs[4]  = st_this_1_2;     /* SetStat(name, float) */
        fs[5]  = st_this_1_3;     /* UpdateAvgRateStat */
        fs[6]  = st_us_GetAch;    /* GetAchievement */
        fs[7]  = st_this_1_1;     /* SetAchievement */
        fs[8]  = st_this_1_1;     /* ClearAchievement */
        fs[10] = st_this_1_0;     /* StoreStats -> true */
        fs[11] = st_this_0_1;     /* GetAchievementIcon(name) */
        fs[12] = st_this_empty_2; /* GetAchievementDisplayAttribute(name, key) */
        fs[13] = st_this_1_3;     /* IndicateAchievementProgress(name, cur, max) */
        fs[21] = st_this_u64_0_1; /* FindLeaderboard(name) */
        fs[23] = st_this_0_2;     /* GetLeaderboardEntryCount(hLead64) */
        fs[26] = st_this_0_3;     /* DownloadLeaderboardEntries(...) */
        g_steam_stats = make_vtable_obj("steam.stats", ns, fs, 40);
    }
    /* ISteamUtils (ISteamUtils005, 32 slots) */
    {
        static char u_buf[32][16];
        const char *ns[32]; tm_shim_fn fs[32];
        for (int i = 0; i < 32; i++) { snprintf(u_buf[i], 16, "u%d", i); ns[i] = u_buf[i]; fs[i] = st_this_0_0; }
        fs[3]  = st_this_country; /* GetIPCountry */
        fs[5]  = st_this_0_3;     /* GetImageSize(iImage, *w, *h) (0x14) */
        fs[6]  = st_this_0_3;     /* GetImageRGBA(iImage, buf, sz) (0x18) */
        fs[9]  = st_this_appid;   /* GetAppID (0x24) */
        fs[10] = st_this_0_1;     /* SetOverlayNotificationPosition */
        fs[11] = st_this_0_2;     /* IsAPICallCompleted */
        fs[12] = st_this_0_1;     /* GetAPICallFailureReason */
        fs[13] = st_this_0_5;     /* GetAPICallResult */
        fs[16] = st_this_0_1;     /* SetWarningMessageHook (0x40) */
        fs[17] = st_this_0_0;     /* IsOverlayEnabled -> false */
        g_steam_utils = make_vtable_obj("steam.utils", ns, fs, 32);
    }
    /* ISteamRemoteStorage (ISteamRemoteStorage008, 32 slots) */
    {
        static char r_buf[32][16];
        const char *ns[32]; tm_shim_fn fs[32];
        for (int i = 0; i < 32; i++) { snprintf(r_buf[i], 16, "r%d", i); ns[i] = r_buf[i]; fs[i] = st_this_0_0; }
        fs[0] = st_rs_FileWrite;
        fs[1] = st_rs_FileRead;
        fs[2] = st_rs_FileForget;
        fs[3] = st_rs_FileDelete;
        fs[4] = st_rs_FileShare;
        fs[5] = st_this_1_2;             /* SetSyncPlatforms */
        fs[6] = st_rs_FileExists;
        fs[7] = st_rs_FileExists;        /* FilePersisted */
        fs[8] = st_rs_GetFileSize;
        fs[9] = st_rs_GetFileTimestamp;
        fs[10] = st_this_0_1;            /* GetSyncPlatforms */
        fs[11] = st_rs_GetFileCount;
        fs[12] = st_rs_GetFileNameAndSize;
        fs[13] = st_rs_GetQuota;
        fs[14] = st_this_1_0;            /* IsCloudEnabledForAccount */
        fs[15] = st_this_1_0;            /* IsCloudEnabledForApp */
        fs[16] = st_this_0_1;            /* SetCloudEnabledForApp */
        g_steam_rs = make_vtable_obj("steam.rs", ns, fs, 32);
    }
    /* Generic empty interfaces for Matchmaking / Networking / MatchmakingServers / GameServer */
    {
        static char m_buf[32][16];
        const char *ns[32]; tm_shim_fn fs[32];
        for (int i = 0; i < 32; i++) { snprintf(m_buf[i], 16, "m%d", i); ns[i] = m_buf[i]; fs[i] = st_this_0_0; }
        g_steam_mm  = make_vtable_obj("steam.mm",  ns, fs, 32);
        {
            tm_shim_fn nfs[32];
            for (int i = 0; i < 32; i++) nfs[i] = st_this_0_0;
            nfs[7] = st_this_1_1; /* AllowP2PPacketRelay(bool) (0x1c) */
            g_steam_net = make_vtable_obj("steam.net", ns, nfs, 32);
        }
        g_steam_mms = make_vtable_obj("steam.mms", ns, fs, 32);
        g_steam_gs  = make_vtable_obj("steam.gs",  ns, fs, 32);
    }
    (void)st_this_empty; (void)st_this_0_3; (void)st_this_0_4; (void)st_this_0_6;
}

static void shim_SteamAPI_Init(void)                { init_steam_objects(); TM_INFO("SteamAPI_Init() -> true (clean-room offline)"); RETC(1); }
static void shim_SteamAPI_Shutdown(void)            { TM_INFO("SteamAPI_Shutdown()"); RETC(0); }
static void shim_SteamAPI_RunCallbacks(void)        { RETC(0); }
static void shim_SteamAPI_RegisterCallback(void)    { RETC(0); }
static void shim_SteamAPI_UnregisterCallback(void)  { RETC(0); }
static void shim_SteamAPI_RegisterCallResult(void)  { RETC(0); }
static void shim_SteamAPI_UnregisterCallResult(void){ RETC(0); }
static void shim_SteamGameServer_Shutdown(void)     { RETC(0); }
static void shim_SteamUser(void)                    { init_steam_objects(); RETC(g_steam_user); }
static void shim_SteamApps(void)                    { init_steam_objects(); RETC(g_steam_apps); }
static void shim_SteamFriends(void)                 { init_steam_objects(); RETC(g_steam_friends); }
static void shim_SteamUserStats(void)               { init_steam_objects(); RETC(g_steam_stats); }
static void shim_SteamUtils(void)                   { init_steam_objects(); RETC(g_steam_utils); }
static void shim_SteamRemoteStorage(void)           { init_steam_objects(); RETC(g_steam_rs); }
static void shim_SteamMatchmaking(void)             { init_steam_objects(); RETC(g_steam_mm); }
static void shim_SteamNetworking(void)              { init_steam_objects(); RETC(g_steam_net); }
static void shim_SteamMatchmakingServers(void)      { init_steam_objects(); RETC(g_steam_mms); }
static void shim_SteamGameServer(void)              { init_steam_objects(); RETC(g_steam_gs); }

static const tm_shim_def dishonored_shims[] = {
    /* MSVCP90.dll (9 imports of Dishonored.exe) */
    { "msvcp90.dll", "?_Lock@_Mutex@std@@QAEXXZ", shim_msvcp90_ret0_this },
    { "msvcp90.dll", "?_Unlock@_Mutex@std@@QAEXXZ", shim_msvcp90_ret0_this },
    { "msvcp90.dll", "?flush@?$basic_ostream@_WU?$char_traits@_W@std@@@std@@QAEAAV12@XZ", shim_msvcp90_ret_this0 },
    { "msvcp90.dll", "?_Osfx@?$basic_ostream@_WU?$char_traits@_W@std@@@std@@QAEXXZ", shim_msvcp90_ret0_this },
    { "msvcp90.dll", "?uncaught_exception@std@@YA_NXZ", shim_msvcp90_uncaught },
    { "msvcp90.dll", "?setstate@?$basic_ios@_WU?$char_traits@_W@std@@@std@@QAEXH_N@Z", shim_msvcp90_setstate },
    { "msvcp90.dll", "?sputn@?$basic_streambuf@_WU?$char_traits@_W@std@@@std@@QAEHPB_WH@Z", shim_msvcp90_sputn },
    { "msvcp90.dll", "?sputc@?$basic_streambuf@_WU?$char_traits@_W@std@@@std@@QAEG_W@Z", shim_msvcp90_sputc },

    /* libcurl.dll (7 imports) */
    { "libcurl.dll", "curl_global_init",    shim_curl_ret0 },
    { "libcurl.dll", "curl_global_cleanup", shim_curl_ret0 },
    { "libcurl.dll", "curl_easy_init",      shim_curl_init },
    { "libcurl.dll", "curl_easy_setopt",    shim_curl_ret0 },
    { "libcurl.dll", "curl_easy_perform",   shim_curl_perform },
    { "libcurl.dll", "curl_easy_cleanup",   shim_curl_ret0 },
    { "libcurl.dll", "curl_slist_append",   shim_curl_slist },

    /* steam_api.dll (18 imports) */
    TM_SHIM("steam_api.dll", SteamAPI_Init),
    TM_SHIM("steam_api.dll", SteamAPI_Shutdown),
    TM_SHIM("steam_api.dll", SteamAPI_RunCallbacks),
    TM_SHIM("steam_api.dll", SteamAPI_RegisterCallback),
    TM_SHIM("steam_api.dll", SteamAPI_UnregisterCallback),
    TM_SHIM("steam_api.dll", SteamAPI_RegisterCallResult),
    TM_SHIM("steam_api.dll", SteamAPI_UnregisterCallResult),
    TM_SHIM("steam_api.dll", SteamGameServer_Shutdown),
    TM_SHIM("steam_api.dll", SteamUser),
    TM_SHIM("steam_api.dll", SteamApps),
    TM_SHIM("steam_api.dll", SteamFriends),
    TM_SHIM("steam_api.dll", SteamUserStats),
    TM_SHIM("steam_api.dll", SteamUtils),
    TM_SHIM("steam_api.dll", SteamRemoteStorage),
    TM_SHIM("steam_api.dll", SteamMatchmaking),
    TM_SHIM("steam_api.dll", SteamNetworking),
    TM_SHIM("steam_api.dll", SteamMatchmakingServers),
    TM_SHIM("steam_api.dll", SteamGameServer),

    /* POWRPROF.dll / faultrep.dll / dbghelp.dll */
    TM_SHIM("powrprof.dll", CallNtPowerInformation),
    TM_SHIM("faultrep.dll", ReportFault),
    { "dbghelp.dll", "SymSetSearchPath",        shim_dbg_ret0_2 },
    { "dbghelp.dll", "SymLoadModule64",         shim_dbg_ret0_7 },
    { "dbghelp.dll", "SymGetModuleBase64",      shim_dbg_ret0_3 },
    { "dbghelp.dll", "SymFunctionTableAccess64",shim_dbg_ret0_3 },
    { "dbghelp.dll", "SymGetSymFromAddr64",     shim_dbg_ret0_4 },
    { "dbghelp.dll", "SymGetLineFromAddr64",    shim_dbg_ret0_4 },
    { "dbghelp.dll", "SymGetModuleInfo64",      shim_dbg_ret0_3 },
    { "dbghelp.dll", "StackWalk64",             shim_dbg_ret0_9 },
    { "dbghelp.dll", "SymGetOptions",           shim_dbg_ret0_0 },
    { "dbghelp.dll", "SymSetOptions",           shim_dbg_ret0_1 },
    { "dbghelp.dll", "SymInitialize",           shim_dbg_ret0_3 },
    { "dbghelp.dll", "MiniDumpWriteDump",       shim_dbg_ret0_7 },

    /* cudart32_30_9.dll (31 __stdcall imports of PhysXCore.dll -> CPU PhysX fallback) */
    { "cudart32_30_9.dll", "__cudaRegisterFatBinary",   shim_cuda_reg_fatbin },
    { "cudart32_30_9.dll", "__cudaUnregisterFatBinary", shim_cuda_ret0_1 },
    { "cudart32_30_9.dll", "__cudaRegisterFunction",    shim_cuda_ret0_10 },
    { "cudart32_30_9.dll", "__cudaRegisterVar",         shim_cuda_ret0_8 },
    { "cudart32_30_9.dll", "__cudaRegisterTexture",     shim_cuda_ret0_7 },
    { "cudart32_30_9.dll", "__cudaRegisterShared",      shim_cuda_ret0_2 },
    { "cudart32_30_9.dll", "cudaCreateChannelDesc",     shim_cuda_create_channel_desc },
    { "cudart32_30_9.dll", "cudaGetErrorString",        shim_cuda_errstr },
    { "cudart32_30_9.dll", "cudaGetLastError",          shim_cuda_nodev_0 },
    { "cudart32_30_9.dll", "cudaGetDeviceProperties",   shim_cuda_nodev_2 },
    { "cudart32_30_9.dll", "cudaMalloc",                shim_cuda_nodev_2 },
    { "cudart32_30_9.dll", "cudaFree",                  shim_cuda_nodev_1 },
    { "cudart32_30_9.dll", "cudaMallocHost",            shim_cuda_nodev_2 },
    { "cudart32_30_9.dll", "cudaFreeHost",              shim_cuda_nodev_1 },
    { "cudart32_30_9.dll", "cudaMemcpy",                shim_cuda_nodev_4 },
    { "cudart32_30_9.dll", "cudaMemcpyAsync",           shim_cuda_nodev_5 },
    { "cudart32_30_9.dll", "cudaMemcpyToSymbolAsync",   shim_cuda_nodev_6 },
    { "cudart32_30_9.dll", "cudaMemset",                shim_cuda_nodev_3 },
    { "cudart32_30_9.dll", "cudaBindTexture",           shim_cuda_nodev_5 },
    { "cudart32_30_9.dll", "cudaUnbindTexture",         shim_cuda_nodev_1 },
    { "cudart32_30_9.dll", "cudaConfigureCall",         shim_cuda_nodev_8 },
    { "cudart32_30_9.dll", "cudaSetupArgument",         shim_cuda_nodev_3 },
    { "cudart32_30_9.dll", "cudaLaunch",                shim_cuda_nodev_1 },
    { "cudart32_30_9.dll", "cudaStreamCreate",          shim_cuda_nodev_1 },
    { "cudart32_30_9.dll", "cudaStreamDestroy",         shim_cuda_nodev_1 },
    { "cudart32_30_9.dll", "cudaThreadSynchronize",     shim_cuda_nodev_0 },
    { "cudart32_30_9.dll", "cudaEventCreate",           shim_cuda_nodev_1 },
    { "cudart32_30_9.dll", "cudaEventRecord",           shim_cuda_nodev_2 },
    { "cudart32_30_9.dll", "cudaEventQuery",            shim_cuda_nodev_1 },
    { "cudart32_30_9.dll", "cudaEventSynchronize",      shim_cuda_nodev_1 },
    { "cudart32_30_9.dll", "cudaEventElapsedTime",      shim_cuda_nodev_3 },

    /* d3d9.dll D3DPERF markers */
    TM_SHIM("d3d9.dll", D3DPERF_BeginEvent),
    TM_SHIM("d3d9.dll", D3DPERF_EndEvent),
    TM_SHIM("d3d9.dll", D3DPERF_SetOptions),

    /* wsock32.dll #51 gethostbyaddr */
    { "wsock32.dll", "#51", shim_wsock_gethostbyaddr },

    /* kernel32.dll Dishonored / PhysX extras */
    TM_SHIM("kernel32.dll", CreateMutexW),
    TM_SHIM("kernel32.dll", CreateProcessW),
    TM_SHIM("kernel32.dll", GetTempPathW),
    TM_SHIM("kernel32.dll", GetComputerNameW),
    TM_SHIM("kernel32.dll", FormatMessageW),
    TM_SHIM("kernel32.dll", RtlCaptureContext),
    TM_SHIM("kernel32.dll", CreateFileMappingA),
    TM_SHIM("kernel32.dll", HeapWalk),
    TM_SHIM("kernel32.dll", GetConsoleScreenBufferInfo),
    { "kernel32.dll", "GetConsoleWindow",           shim_dbg_ret0_0 },
    { "kernel32.dll", "SetConsoleScreenBufferSize", shim_dbg_ret1_2 },
    { "kernel32.dll", "SetConsoleTextAttribute",    shim_dbg_ret1_2 },
    { "kernel32.dll", "SetConsoleTitleW",           shim_dbg_ret1_1 },

    /* user32.dll Dishonored extras */
    TM_SHIM("user32.dll", CallWindowProcW),
    TM_SHIM("user32.dll", SetActiveWindow),
    TM_SHIM("user32.dll", GetCapture),
    TM_SHIM("user32.dll", SetCapture),
    TM_SHIM("user32.dll", ReleaseCapture),
    TM_SHIM("user32.dll", GetClipCursor),
    TM_SHIM("user32.dll", MapWindowPoints),
    TM_SHIM("user32.dll", LoadKeyboardLayoutW),
    TM_SHIM("user32.dll", MapVirtualKeyW),
    TM_SHIM("user32.dll", MapVirtualKeyExW),
    TM_SHIM("user32.dll", GetMessageW),
    TM_SHIM("user32.dll", GetWindowPlacement),
    { "user32.dll", "SetWindowPlacement",           shim_dbg_ret1_2 },
    { "user32.dll", "UnloadKeyboardLayout",         shim_dbg_ret1_1 },
    { "user32.dll", "RegisterDeviceNotificationW",  shim_dbg_ret1_3 },
    { "user32.dll", "UnregisterDeviceNotification", shim_dbg_ret1_1 },
    { "user32.dll", "PostThreadMessageW",           shim_dbg_ret1_4 },
    { "user32.dll", "PostMessageW",                 shim_dbg_ret1_4 },
    { "user32.dll", "SetWindowsHookExW",            shim_dbg_ret0_4 },
    { "user32.dll", "InvalidateRect",               shim_dbg_ret1_3 },
    { "user32.dll", "DrawStateW",                   shim_dbg_ret1_10 },
    { "user32.dll", "DialogBoxParamW",              shim_dbg_ret0_5 },
    { "user32.dll", "EndDialog",                    shim_dbg_ret1_2 },
    { "user32.dll", "GetDlgItem",                   shim_dbg_ret0_2 },
    { "user32.dll", "SetDlgItemTextW",              shim_dbg_ret1_3 },
    { "user32.dll", "RegisterHotKey",               shim_dbg_ret1_4 },
    { "user32.dll", "UnregisterHotKey",             shim_dbg_ret1_2 },

    /* gdi32.dll Dishonored extras */
    TM_SHIM("gdi32.dll", GetObjectW),
    TM_SHIM("gdi32.dll", CreateFontIndirectW),
    TM_SHIM("gdi32.dll", GetTextExtentPoint32W),
    { "gdi32.dll", "SetBkColor",                    shim_dbg_ret0_2 },
    { "gdi32.dll", "SetBkMode",                     shim_dbg_ret1_2 },
    { "gdi32.dll", "SetTextColor",                  shim_dbg_ret0_2 },
    { "gdi32.dll", "TextOutW",                      shim_dbg_ret1_5 },

    /* advapi32.dll Dishonored extras */
    TM_SHIM("advapi32.dll", RegCreateKeyExW),
    TM_SHIM("advapi32.dll", RegSetValueExW),
    TM_SHIM("advapi32.dll", RegDeleteValueW),
    TM_SHIM("advapi32.dll", RegQueryInfoKeyW),

    /* ole32.dll Dishonored extras */
    TM_SHIM("ole32.dll", StringFromGUID2),
};

void dishonored_shims_register(void) {
    tm_register_shims(dishonored_shims, sizeof dishonored_shims / sizeof dishonored_shims[0]);
    g_wcerr_va = tm_galloc(256);
    memset(G2H(g_wcerr_va), 0, 256);
    tm_register_data_import("msvcp90.dll", "?wcerr@std@@3V?$basic_ostream@_WU?$char_traits@_W@std@@@1@A", g_wcerr_va);
}
