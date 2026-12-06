/*
 * NocturneFix - correções para Nocturne (1999, Terminal Reality) v1.0
 * Roda no Windows e no Linux (Wine). Sem runtime C: só API Win32.
 *
 *  1) primária 8bpp sem DDSCAPS_3DDEVICE (crash em setpal em drivers modernos/Wine)
 *  2) timer QPC absoluto (o original truncava deltas -> loadings/transições lentíssimos)
 *  3) sem vídeo de abertura
 *  4) limitador de 60 FPS + Sleep nas esperas ativas (CPU/GPU no máximo à toa)
 *  5) menu de opções lista resoluções altas (até 1920x1200, filtradas pelo desktop)
 *  6) "Skip cinematic" sem ponto de pulo não trava mais o jogo
 *  + tridx9.dll: renderizador Direct3D 9 próprio (substitui o tridx7 DX7; sem limite de 1024 linhas),
 *    com fundos ampliados por bicúbico + nitidez adaptativa, filtro anisotrópico 16x e vsync,
 *    recuperação de dispositivo perdido (alt-tab) e HUD/master Z sem leitura da GPU (consumo como o original)
 *  + nocturne.ini: 3D por hardware via tridx9, resolução pela tela
 *  + Wine: csmt=0
 */
typedef unsigned char u8; typedef unsigned int u32; typedef unsigned long long u64;
typedef void *HANDLE; typedef int BOOL; typedef unsigned long DWORD;
#define WINAPI __stdcall
#define DECL __declspec(dllimport) WINAPI

/* kernel32 */
DECL HANDLE GetStdHandle(DWORD);
DECL BOOL WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
DECL BOOL ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
DECL HANDLE CreateFileA(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
DECL BOOL CloseHandle(HANDLE);
DECL DWORD GetFileSize(HANDLE, DWORD *);
DECL void *VirtualAlloc(void *, unsigned long, DWORD, DWORD);
DECL char *GetCommandLineA(void);
DECL DWORD GetModuleFileNameA(HANDLE, char *, DWORD);
DECL HANDLE GetModuleHandleA(const char *);
DECL void *GetProcAddress(HANDLE, const char *);
DECL BOOL CopyFileA(const char *, const char *, BOOL);
DECL DWORD GetFileAttributesA(const char *);
DECL BOOL WritePrivateProfileStringA(const char *, const char *, const char *, const char *);
DECL DWORD GetLastError(void);
DECL BOOL SetConsoleOutputCP(u32);
DECL void ExitProcess(u32);
DECL BOOL CreateDirectoryA(const char *, void *);
/* user32 */
DECL int GetSystemMetrics(int);
/* advapi32 */
DECL long RegCreateKeyExA(HANDLE, const char *, DWORD, char *, DWORD, DWORD, void *, HANDLE *, DWORD *);
DECL long RegSetValueExA(HANDLE, const char *, DWORD, DWORD, const void *, DWORD);
DECL long RegCloseKey(HANDLE);
/* comdlg32 */
typedef struct {
    DWORD lStructSize; HANDLE hwndOwner, hInstance; const char *lpstrFilter; char *lpstrCustomFilter;
    DWORD nMaxCustFilter, nFilterIndex; char *lpstrFile; DWORD nMaxFile; char *lpstrFileTitle;
    DWORD nMaxFileTitle; const char *lpstrInitialDir, *lpstrTitle; DWORD Flags;
    unsigned short nFileOffset, nFileExtension; const char *lpstrDefExt; long lCustData;
    void *lpfnHook; const char *lpTemplateName; void *pvReserved; DWORD dwReserved, FlagsEx;
} OPENFILENAMEA;
DECL BOOL GetOpenFileNameA(OPENFILENAMEA *);

#define INVALID_HANDLE ((HANDLE)(long)-1)
#define HKCU ((HANDLE)(unsigned long)0x80000001)

#include "patchdata.h"
#include "tridx9_dll.h"

/* ---------- utilidades sem CRT ---------- */
void *memset(void *d, int c, unsigned n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }
int _fltused = 0;
static unsigned slen(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static void scat(char *d, const char *s) { d += slen(d); while ((*d++ = *s++)); }
static void scpy(char *d, const char *s) { while ((*d++ = *s++)); }
static int meq(const u8 *a, const u8 *b, unsigned n) { while (n--) if (*a++ != *b++) return 0; return 1; }
static void utoa(unsigned v, char *o) { char t[12]; int i = 0; do t[i++] = '0' + v % 10; while (v /= 10); while (i) *o++ = t[--i]; *o = 0; }

static HANDLE out;
static void p(const char *s) { DWORD w; WriteFile(out, s, slen(s), &w, 0); }
static void pause_exit(u32 code) {
    char b[8]; DWORD r; p("\r\nPressione Enter para sair / Press Enter to exit...");
    ReadFile(GetStdHandle((DWORD)-10), b, sizeof b, &r, 0); ExitProcess(code);
}

/* ---------- SHA-256 ---------- */
static const u32 K[64] = {
 0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,
 0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
 0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,
 0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
 0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,
 0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
#define ROR(x,n) (((x)>>(n))|((x)<<(32-(n))))
static void sha_block(u32 *h, const u8 *b) {
    u32 w[64], a, bb, c, d, e, f, g, hh, i, t1, t2;
    for (i = 0; i < 16; i++) w[i] = (u32)b[4*i]<<24 | (u32)b[4*i+1]<<16 | (u32)b[4*i+2]<<8 | b[4*i+3];
    for (; i < 64; i++) w[i] = (ROR(w[i-2],17)^ROR(w[i-2],19)^(w[i-2]>>10)) + w[i-7] + (ROR(w[i-15],7)^ROR(w[i-15],18)^(w[i-15]>>3)) + w[i-16];
    a=h[0]; bb=h[1]; c=h[2]; d=h[3]; e=h[4]; f=h[5]; g=h[6]; hh=h[7];
    for (i = 0; i < 64; i++) {
        t1 = hh + (ROR(e,6)^ROR(e,11)^ROR(e,25)) + ((e&f)^(~e&g)) + K[i] + w[i];
        t2 = (ROR(a,2)^ROR(a,13)^ROR(a,22)) + ((a&bb)^(a&c)^(bb&c));
        hh=g; g=f; f=e; e=d+t1; d=c; c=bb; bb=a; a=t1+t2;
    }
    h[0]+=a; h[1]+=bb; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
}
static void sha256(const u8 *m, u32 n, u8 *dig) {
    u32 h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    u8 t[128]; u32 i, r; u64 bits = (u64)n * 8;
    for (i = 0; i + 64 <= n; i += 64) sha_block(h, m + i);
    r = n - i; memset(t, 0, sizeof t); memcpy(t, m + i, r); t[r] = 0x80;
    r = (r < 56) ? 64 : 128;
    for (i = 0; i < 8; i++) t[r - 1 - i] = (u8)(bits >> (8 * i));
    sha_block(h, t); if (r == 128) sha_block(h, t + 64);
    for (i = 0; i < 32; i++) dig[i] = (u8)(h[i/4] >> (24 - 8*(i%4)));
}

/* ---------- arquivo ---------- */
static u8 *read_all(const char *path, u32 *n) {
    HANDLE f = CreateFileA(path, 0x80000000 /*GENERIC_READ*/, 1, 0, 3 /*OPEN_EXISTING*/, 0, 0);
    u8 *b; DWORD r;
    if (f == INVALID_HANDLE) return 0;
    *n = GetFileSize(f, 0);
    b = VirtualAlloc(0, *n + 16, 0x3000, 4);
    if (!b || !ReadFile(f, b, *n, &r, 0) || r != *n) { CloseHandle(f); return 0; }
    CloseHandle(f); return b;
}
static int write_all(const char *path, const u8 *b, u32 n) {
    HANDLE f = CreateFileA(path, 0x40000000 /*GENERIC_WRITE*/, 0, 0, 2 /*CREATE_ALWAYS*/, 0x80, 0);
    DWORD w; int ok;
    if (f == INVALID_HANDLE) return 0;
    ok = WriteFile(f, b, n, &w, 0) && w == n;
    CloseHandle(f); return ok;
}
static int exists(const char *p_) { return GetFileAttributesA(p_) != 0xFFFFFFFF; }
static void dirname_of(char *p_) { int i = slen(p_); while (i > 0 && p_[i-1] != '\\' && p_[i-1] != '/') i--; p_[i] = 0; }

/* ---------- argumento / localização ---------- */
static void first_arg(char *dst) {
    char *c = GetCommandLineA(); dst[0] = 0;
    if (*c == '"') { c++; while (*c && *c != '"') c++; if (*c) c++; } else { while (*c && *c != ' ') c++; }
    while (*c == ' ') c++;
    if (!*c) return;
    if (*c == '"') { c++; while (*c && *c != '"') *dst++ = *c++; } else { while (*c && *c != ' ') *dst++ = *c++; }
    *dst = 0;
}
static int locate(char *path) {
    char d[600];
    first_arg(path); if (path[0] && exists(path)) return 1;
    GetModuleFileNameA(0, d, sizeof d); dirname_of(d); scat(d, "nocturne.exe");
    if (exists(d)) { scpy(path, d); return 1; }
    if (exists("nocturne.exe")) { scpy(path, "nocturne.exe"); return 1; }
    {   OPENFILENAMEA o; memset(&o, 0, sizeof o); path[0] = 0;
        o.lStructSize = sizeof o; o.lpstrFilter = "nocturne.exe\0nocturne.exe\0*.exe\0*.exe\0";
        o.lpstrFile = path; o.nMaxFile = 600; o.lpstrTitle = "Selecione o nocturne.exe / Select nocturne.exe";
        o.Flags = 0x1000 | 0x800; /* FILEMUSTEXIST | PATHMUSTEXIST */
        return GetOpenFileNameA(&o);
    }
}

/* ---------- ini ---------- */
static const unsigned RES[][2] = { {640,480},{800,600},{1024,768},{1280,1024},{1440,900},{1600,900},{1680,1050},{1920,1080},{1920,1200} };
static void configure_ini(const char *exe_path) {
    char ini[600], sys[600], wx[12], hy[12], dll[600]; int sw = GetSystemMetrics(0), sh = GetSystemMetrics(1), i, pick = -1;
    unsigned dr = sh ? (unsigned)sw * 1000 / sh : 1600;
    /* maior resolução da lista que cabe na tela com a mesma proporção; senão a maior que cabe */
    for (i = 8; i >= 0 && pick < 0; i--) {
        unsigned r = RES[i][0] * 1000 / RES[i][1];
        if ((int)RES[i][0] <= sw && (int)RES[i][1] <= sh && (r > dr ? r - dr : dr - r) <= 40) pick = i;
    }
    for (i = 8; i >= 0 && pick < 0; i--) if ((int)RES[i][0] <= sw && (int)RES[i][1] <= sh) pick = i;
    if (pick < 0) pick = 0;
    /* renderizador Direct3D 9 */
    scpy(dll, exe_path); dirname_of(dll); scat(dll, "tridx9.dll");
    if (!write_all(dll, TRIDX9_DLL, sizeof TRIDX9_DLL)) { p("[x] Não consegui gravar o tridx9.dll.\r\n"); pause_exit(1); }
    p("[ok] tridx9.dll (renderizador Direct3D 9) instalado\r\n");
    scpy(sys, exe_path); dirname_of(sys); scat(sys, "system"); CreateDirectoryA(sys, 0);
    scpy(ini, sys); scat(ini, "\\nocturne.ini");
    utoa(RES[pick][0], wx); utoa(RES[pick][1], hy);
    WritePrivateProfileStringA("Graphics", "useDirect3D", "1", ini);
    WritePrivateProfileStringA("Graphics", "rendererDLLPath", "tridx9.dll", ini);
    WritePrivateProfileStringA("Graphics", "gamePIXX", wx, ini);
    WritePrivateProfileStringA("Graphics", "gamePIXY", hy, ini);
    WritePrivateProfileStringA("Graphics", "gameBPP", "32", ini);
    WritePrivateProfileStringA("Graphics", "firstTimeFlag", "0", ini); /* senão o 1º uso volta p/ 640x480 software */
    p("[ok] nocturne.ini: Direct3D 9, "); p(wx); p("x"); p(hy);
    utoa(sw, wx); utoa(sh, hy); p(" (tela "); p(wx); p("x"); p(hy); p(") - mude em Options > Graphic options\r\n");
}

/* ---------- Wine ---------- */
static void configure_wine(void) {
    const char *(*ver)(void) = (const char *(*)(void))GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version");
    HANDLE k; DWORD zero = 0;
    if (!ver) { p("[i]  Windows nativo detectado.\r\n"); return; }
    p("[i]  Wine "); p(ver()); p(" detectado.\r\n");
    if (RegCreateKeyExA(HKCU, "Software\\Wine\\Direct3D", 0, 0, 0, 0xF003F, 0, &k, 0) == 0) {
        RegSetValueExA(k, "csmt", 0, 4 /*REG_DWORD*/, &zero, 4); RegCloseKey(k);
        p("[ok] Wine: csmt=0 (menos CPU no 3D)\r\n");
    }
    /* Wayland primeiro: o driver Wayland emula as trocas de resolução escalando p/ tela cheia;
       sem Wayland disponível o Wine cai no X11 normalmente */
    if (RegCreateKeyExA(HKCU, "Software\\Wine\\Drivers", 0, 0, 0, 0xF003F, 0, &k, 0) == 0) {
        RegSetValueExA(k, "Graphics", 0, 1 /*REG_SZ*/, "wayland,x11", 12); RegCloseKey(k);
        p("[ok] Wine: driver gráfico wayland,x11 (tela cheia escalada no Wayland)\r\n");
    }
}

void mainCRTStartup(void) {
    char path[600], bak[620]; u8 dig[32], *b; u32 n, i;
    out = GetStdHandle((DWORD)-11); SetConsoleOutputCP(65001);
    p("NocturneFix 1.4 - Nocturne (1999) v1.0\r\n"
      "  crash 8 bits | timer/loadings | sem vídeo de abertura | 60 FPS | Direct3D 9 até 1920x1200\r\n\r\n");

    if (!locate(path)) { p("[x] nocturne.exe não encontrado / not found.\r\n"); pause_exit(1); }
    p("[i]  "); p(path); p("\r\n");
    if (!(b = read_all(path, &n))) { p("[x] Não consegui ler o arquivo / cannot read file.\r\n"); pause_exit(1); }
    sha256(b, n, dig);

    if (n == EXE_SIZE && !meq(dig, SHA_PATCHED, 32) && !meq(dig, SHA_ORIG, 32)) {
        /* exe corrigido por uma versão anterior do fix: recomeça do backup original, se ele existir */
        u8 *o; u32 on; u8 od[32];
        scpy(bak, path); scat(bak, ".orig");
        if (exists(bak) && (o = read_all(bak, &on)) && on == EXE_SIZE && (sha256(o, on, od), meq(od, SHA_ORIG, 32))) {
            p("[i]  Versão anterior do fix detectada: atualizando a partir do nocturne.exe.orig\r\n");
            b = o; memcpy(dig, od, 32);
        }
    }
    if (n == EXE_SIZE && meq(dig, SHA_PATCHED, 32)) {
        p("[ok] Executável já está corrigido / already patched.\r\n");
    } else if (n == EXE_SIZE && meq(dig, SHA_ORIG, 32)) {
        for (i = 0; i < sizeof PATCHES / sizeof PATCHES[0]; i++) {
            if (!meq(b + PATCHES[i].off, PATCHES[i].o, PATCHES[i].len)) { p("[x] Bytes inesperados.\r\n"); pause_exit(1); }
            memcpy(b + PATCHES[i].off, PATCHES[i].n, PATCHES[i].len);
        }
        sha256(b, n, dig);
        if (!meq(dig, SHA_PATCHED, 32)) { p("[x] Erro interno no patch.\r\n"); pause_exit(1); }
        scpy(bak, path); scat(bak, ".orig");
        if (!exists(bak) && !CopyFileA(path, bak, 1)) {
            p("[x] Sem permissão para gravar na pasta do jogo.\r\n"
              "    Execute como administrador / run as administrator.\r\n"); pause_exit(1);
        }
        if (!write_all(path, b, n)) {
            p("[x] Não consegui gravar o nocturne.exe (jogo aberto? sem permissão?).\r\n"
              "    Feche o jogo ou execute como administrador.\r\n"); pause_exit(1);
        }
        p("[ok] Patches aplicados. Backup: "); p(bak); p("\r\n");
    } else {
        p("[x] Versão não suportada: só o nocturne.exe do CD v1.0 (inglês) original.\r\n"
          "    Unsupported version: only the original v1.0 (English) CD executable.\r\n"
          "    Se já aplicou outro patch, restaure o original primeiro.\r\n");
        pause_exit(1);
    }
    configure_ini(path);
    configure_wine();
    p("\r\nPronto! Para desfazer, troque nocturne.exe por nocturne.exe.orig.\r\n"
      "Done! To undo, replace nocturne.exe with nocturne.exe.orig.\r\n");
    pause_exit(0);
}
