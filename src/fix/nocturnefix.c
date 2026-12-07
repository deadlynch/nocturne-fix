/*
 * NocturneFix - correções para Nocturne (1999, Terminal Reality)
 * Roda no Windows e no Linux (Wine). Sem runtime C: só API Win32.
 *
 *  0) atualiza o jogo para a v1.00.52 = patch oficial (nocpatch2, jan/2000: scripts da história, som ambiente
 *     do Ato 1, mixagem de som), embutido como deltas próprios verificados por SHA-256 (sem o instalador/RTPatch)
 *
 *  1) primária 8bpp sem DDSCAPS_3DDEVICE (crash em setpal em drivers modernos/Wine)
 *  2) timer QPC absoluto (o original truncava deltas -> loadings/transições lentíssimos)
 *  3) sem vídeo de abertura
 *  4) limitador de 60 FPS + Sleep nas esperas ativas (CPU/GPU no máximo à toa)
 *  5) menu de opções lista resoluções altas (até 1920x1200, filtradas pelo desktop)
 *  6) "Skip cinematic" sem ponto de pulo não trava mais o jogo
 *  7) fechar a janela (Alt+F4/X) encerra o jogo (antes: page fault ao desenhar com a janela destruída)
 *  8) som 3D: ouvinte no herói (antes na câmera fixa), orientação da câmera
 *  + tridx9.dll: renderizador Direct3D 9 próprio (substitui o tridx7 DX7; sem limite de 1024 linhas),
 *    com fundos ampliados por bicúbico + nitidez adaptativa, filtro anisotrópico 16x e vsync,
 *    recuperação de dispositivo perdido (alt-tab) e HUD/master Z sem leitura da GPU (consumo como o original)
 *  + nocturne.ini: 3D por hardware via tridx9, resolução pela tela
 *  + Wine: csmt=0
 *
 * Blair Witch Vol. I, II e III (mesmo motor): exes corrigidos por deltas próprios (recurso 102, tools/mk_bwdelta.py:
 * 8 bits, timer, 60 FPS, menu de resolução até 1920x1200, fechar a janela encerra o jogo, crash de som em falas
 * repetidas, ouvinte 3D no herói) + tridx9 variante BW
 * instalado como tridx7.dll (o jogo regrava rendererDLLPath ao sair das opções) + ini do volume.
 *
 * Nos quatro jogos: sons de armas remasterizados (gunfx.h) a partir dos WAVs do próprio .POD, anexados no fim
 * do arquivo; "NocturneFix --som-original" desfaz (tabela original guardada em <pod>.nfsom).
 * E áudio moderno: DSOAL + OpenAL Soft (LGPL, sem modificação; licenças em DSOAL-LICENCAS.txt), 48 kHz/bsinc24,
 * HRTF com --fone; ini do jogo no caminho de hardware; no Wine, AppDefaults\<exe>\DllOverrides dsound=native,builtin.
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
DECL HANDLE FindResourceA(HANDLE, const char *, const char *);
DECL HANDLE LoadResource(HANDLE, HANDLE);
DECL void *LockResource(HANDLE);
DECL DWORD SizeofResource(HANDLE, HANDLE);
DECL BOOL DeleteFileA(const char *);
DECL BOOL MoveFileA(const char *, const char *);
DECL BOOL VirtualFree(void *, unsigned long, DWORD);
DECL DWORD SetFilePointer(HANDLE, long, long *, DWORD);
DECL BOOL SetEndOfFile(HANDLE);
typedef struct { DWORD attr, t[6], szh, szl, r0, r1; char name[260], alt[14]; } FINDDATA;
DECL HANDLE FindFirstFileA(const char *, FINDDATA *);
DECL BOOL FindNextFileA(HANDLE, FINDDATA *);
DECL BOOL FindClose(HANDLE);
DECL DWORD GetPrivateProfileStringA(const char *, const char *, const char *, char *, DWORD, const char *);
DECL DWORD GetFullPathNameA(const char *, DWORD, char *, char **);
DECL int MultiByteToWideChar(u32, DWORD, const char *, int, unsigned short *, int);
DECL int WideCharToMultiByte(u32, DWORD, const unsigned short *, int, char *, int, const char *, BOOL *);
/* user32 */
DECL int GetSystemMetrics(int);
/* advapi32 */
DECL long RegCreateKeyExA(HANDLE, const char *, DWORD, char *, DWORD, DWORD, void *, HANDLE *, DWORD *);
DECL long RegSetValueExA(HANDLE, const char *, DWORD, DWORD, const void *, DWORD);
DECL long RegCloseKey(HANDLE);
DECL long RegOpenKeyExA(HANDLE, const char *, DWORD, DWORD, HANDLE *);
DECL long RegDeleteValueA(HANDLE, const char *);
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
#include "tridx9bw_dll.h"

/* ---------- utilidades sem CRT ---------- */
void *memset(void *d, int c, unsigned n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }
void *memmove(void *d, const void *s, unsigned n) { u8 *p = d; const u8 *q = s; if (p < q) while (n--) *p++ = *q++; else { p += n; q += n; while (n--) *--p = *--q; } return d; }
int memcmp(const void *a, const void *b, unsigned n) { const u8 *x = a, *y = b; for (; n; n--, x++, y++) if (*x != *y) return *x - *y; return 0; }
int _fltused = 0;
static unsigned slen(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static void scat(char *d, const char *s) { d += slen(d); while ((*d++ = *s++)); }
static void scpy(char *d, const char *s) { while ((*d++ = *s++)); }
static int meq(const u8 *a, const u8 *b, unsigned n) { while (n--) if (*a++ != *b++) return 0; return 1; }
static void utoa(unsigned v, char *o) { char t[12]; int i = 0; do t[i++] = '0' + v % 10; while (v /= 10); while (i) *o++ = t[--i]; *o = 0; }

static HANDLE out;
static void p(const char *s) { DWORD w; WriteFile(out, s, slen(s), &w, 0); }
/* caminhos vêm na página ANSI; o console está em UTF-8 */
static void pa(const char *s) {
    static unsigned short w[700]; static char u[2100];
    if (MultiByteToWideChar(0 /*CP_ACP*/, 0, s, -1, w, 700) && WideCharToMultiByte(65001, 0, w, -1, u, sizeof u, 0, 0)) p(u); else p(s);
}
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
    {   static const char *const N[3] = { "nocturne.exe", "blairwitch2.exe", "bw3.exe" }; int i;
        for (i = 0; i < 3; i++) {
            GetModuleFileNameA(0, d, sizeof d); dirname_of(d); scat(d, N[i]);
            if (exists(d)) { scpy(path, d); return 1; }
            if (exists(N[i])) { scpy(path, N[i]); return 1; }
        }
    }
    {   OPENFILENAMEA o; memset(&o, 0, sizeof o); path[0] = 0;
        o.lStructSize = sizeof o; o.lpstrFilter = "Nocturne / Blair Witch\0nocturne.exe;blairwitch2.exe;bw3.exe\0*.exe\0*.exe\0";
        o.lpstrFile = path; o.nMaxFile = 600; o.lpstrTitle = "Selecione o exe do jogo / Select the game exe";
        o.Flags = 0x1000 | 0x800; /* FILEMUSTEXIST | PATHMUSTEXIST */
        return GetOpenFileNameA(&o);
    }
}

/* ---------- ini ---------- */
static const unsigned RES[][2] = { {640,480},{800,600},{1024,768},{1280,1024},{1440,900},{1600,900},{1680,1050},{1920,1080},{1920,1200} };
/* tabela do menu do Blair Witch (src/asm/bwres.s) */
static const unsigned RESBW[][2] = { {640,480},{800,600},{1024,768},{1440,900},{1280,960},{1680,1050},{1920,1080},{1600,1200},{1920,1200} };
/* maior resolução da lista que cabe na tela com a mesma proporção; senão a maior que cabe */
static int pick_res(const unsigned (*T)[2], int n) {
    int sw = GetSystemMetrics(0), sh = GetSystemMetrics(1), i, pick = -1;
    unsigned dr = sh ? (unsigned)sw * 1000 / sh : 1600;
    for (i = n - 1; i >= 0 && pick < 0; i--) {
        unsigned r = T[i][0] * 1000 / T[i][1];
        if ((int)T[i][0] <= sw && (int)T[i][1] <= sh && (r > dr ? r - dr : dr - r) <= 40) pick = i;
    }
    for (i = n - 1; i >= 0 && pick < 0; i--) if ((int)T[i][0] <= sw && (int)T[i][1] <= sh) pick = i;
    return pick < 0 ? 0 : pick;
}
static void configure_ini(const char *exe_path) {
    char ini[600], sys[600], wx[12], hy[12], dll[600]; int sw = GetSystemMetrics(0), sh = GetSystemMetrics(1), pick = pick_res(RES, 9);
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

/* ---------- patch oficial 1.00.52: deltas próprios (tools/mk_v52delta.py), sem o RTPatch ---------- */
/* aplica um delta ('C' off len | 'A' len bytes | 'E'); devolve 0 se malformado */
static int undelta(const u8 *old, u32 on, const u8 *d, u32 dn, u8 *dst, u32 nn) {
    u32 pos = 0, q = 0, o, l;
    for (;;) {
        if (q >= dn) return 0;
        if (d[q] == 'E') return pos == nn;
        if (d[q] == 'C') { if (q + 9 > dn) return 0; memcpy(&o, d + q + 1, 4); memcpy(&l, d + q + 5, 4); q += 9;
            if (o > on || l > on - o || l > nn - pos) return 0; memcpy(dst + pos, old + o, l); pos += l; }
        else if (d[q] == 'A') { if (q + 5 > dn) return 0; memcpy(&l, d + q + 1, 4); q += 5;
            if (l > dn - q || l > nn - pos) return 0; memcpy(dst + pos, d + q, l); q += l; pos += l; }
        else return 0;
    }
}
/* devolve 1 se o nocturne.exe foi atualizado */
static int apply_official(const char *dir, int skip_exe) {
    HANDLE r = FindResourceA(0, (const char *)101, (const char *)10 /*RT_RCDATA*/);
    const u8 *b = r ? LockResource(LoadResource(0, r)) : 0; u32 n, k, q = 8, sz = r ? SizeofResource(0, r) : 0; int exe_ok = 0;
    if (!b || sz < 8 || !meq(b, (const u8 *)"NFD1", 4)) { p("[!]  Pacote do patch oficial ausente.\r\n"); return 0; }
    memcpy(&n, b + 4, 4);
    for (k = 0; k < n; k++) {
        static char path[700], tmp[720]; const u8 *e = b + q; u32 nn, dn, on; u8 *old, *nw, dig[32]; const char *msg;
        memcpy(&nn, e + 96, 4); memcpy(&dn, e + 100, 4); q += 104 + dn;
        if (q > sz) { p("[!]  Pacote do patch oficial corrompido.\r\n"); return exe_ok; }
        if (k == 0 && skip_exe) continue;
        scpy(path, dir); scat(path, (const char *)e);
        p("     "); p((const char *)e); p(": ");
        if (!exists(path)) { p("ausente (instalação mínima), pulado\r\n"); continue; }
        if (!(old = read_all(path, &on))) { p("não consegui ler\r\n"); continue; }
        sha256(old, on, dig); msg = 0;
        if (meq(dig, e + 64, 32)) msg = "já atualizado\r\n";
        else if (!meq(dig, e + 32, 32)) msg = "versão diferente, mantido\r\n";
        else if (!(nw = VirtualAlloc(0, nn + 16, 0x3000, 4))) msg = "sem memória\r\n";
        else {
            if (!undelta(old, on, e + 104, dn, nw, nn) || (sha256(nw, nn, dig), !meq(dig, e + 64, 32))) msg = "erro no delta, mantido\r\n";
            else {
                scpy(tmp, path); scat(tmp, ".nf_tmp");
                if (!write_all(tmp, nw, nn)) msg = "sem permissão de escrita\r\n";
                else if (!DeleteFileA(path) || !MoveFileA(tmp, path)) { DeleteFileA(tmp); msg = "não consegui substituir (em uso?)\r\n"; }
                else msg = "atualizado\r\n";
            }
            VirtualFree(nw, 0, 0x8000);
        }
        VirtualFree(old, 0, 0x8000);
        p(msg);
        if (k == 0 && msg[0] == 'a' && msg[1] == 't') exe_ok = 1;
    }
    return exe_ok;
}

/* ---------- sons de armas remasterizados (gunfx.h) ---------- */
static void *gfx_alloc(u32 n) { return VirtualAlloc(0, n ? n : 1, 0x3000, 4); }
static void gfx_free(void *p_) { VirtualFree(p_, 0, 0x8000); }
static int gfx_rd(void *h, u32 off, void *b, u32 n) { DWORD r; return SetFilePointer(h, (long)off, 0, 0) == off && ReadFile(h, b, n, &r, 0) && r == n; }
static int gfx_wr(void *h, u32 off, const void *b, u32 n) { DWORD w; return SetFilePointer(h, (long)off, 0, 0) == off && WriteFile(h, b, n, &w, 0) && w == n; }
static u32 gfx_size(void *h) { return GetFileSize(h, 0); }
static int gfx_trunc(void *h, u32 n) { return SetFilePointer(h, (long)n, 0, 0) == n && SetEndOfFile(h); }
static u8 *gfx_readfile(const char *p_, u32 *n) { return read_all(p_, n); }
static int gfx_writefile(const char *p_, const void *b, u32 n) { return write_all(p_, b, n); }
static void gfx_delete(const char *p_) { DeleteFileA(p_); }
#include "gunfx.h"

/* opções de linha de comando: --som-original (desfaz sons e DSOAL), --fone / --caixas (HRTF) */
static int contains(const u8 *b, u32 n, const char *k) {
    u32 l = slen(k), i; if (n < l) return 0;
    for (i = 0; i + l <= n; i++) if (meq(b + i, (const u8 *)k, l)) return 1;
    return 0;
}
static int has_arg(const char *k) { const char *c = GetCommandLineA(); return contains((const u8 *)c, slen(c), k); }
static int som_original(void) { return has_arg("--som-original"); }
/* sons de armas + reverb por câmera em todos os .POD da pasta (mesmo mecanismo reversível: <pod>.nfsom).
   jogo: 'N' Nocturne, '1'..'3' Blair Witch (seleciona as linhas da tabela de reverb, recurso 106). silencioso: só desfaz. */
static const u8 *res_get(int id, u32 *n);
/* ambiente estéreo envolvente só com o DSOAL (o jogo cria esses buffers como 3D; o DirectSound do Windows recusa 3D estéreo) */
static int dsoal_vai_estar(const char *dir) {
    static char d[700]; u32 n1; const u8 *D1 = res_get(103, &n1); u32 cn; u8 *c; int r;
    scpy(d, dir); scat(d, "dsound.dll");
    if (som_original() || !D1) return 0;
    if (!exists(d)) return 1;
    c = read_all(d, &cn); r = c && cn == n1 && meq(c, D1, cn); if (c) VirtualFree(c, 0, 0x8000);
    return r;
}
static void pods_todos(const char *dir, char jogo, int silencioso) {
    static char pat[700], path[700], side[720]; FINDDATA fd; HANDLE fh, f; char num[12];
    int rest = silencioso || som_original(), armas = 0, cens = 0, cams = 0, falhas = 0, erros = 0, abertos = 0, falas = 0;
    u32 rn = 0; const u8 *rt = res_get(106, &rn);
    gx_rvtab = (const char *)rt; gx_rvn = rt ? rn : 0; gx_jogo = jogo; gx_amb_st = dsoal_vai_estar(dir); gx_falas = 1;
    scpy(pat, dir); scat(pat, "*.pod");
    if ((fh = FindFirstFileA(pat, &fd)) == INVALID_HANDLE) { if (!silencioso) p("[!]  Nenhum .POD na pasta do jogo: som mantido.\r\n"); return; }
    if (!rest) p("[..] Sons, falas e reverb por cenário (pode levar alguns segundos)...\r\n");
    do {
        int r, fa, ca;
        if (fd.attr & 0x10) continue;
        scpy(path, dir); scat(path, fd.name); scpy(side, path); scat(side, ".nfsom");
        if (silencioso && !exists(side)) continue;
        f = CreateFileA(path, 0xC0000000 /*GENERIC_READ|WRITE*/, 1, 0, 3 /*OPEN_EXISTING*/, 0, 0);
        if (f == INVALID_HANDLE) { abertos++; continue; }
        r = gx_pod(f, side, rest, &fa, &ca);
        CloseHandle(f);
        if (r == -2 || r == -3) erros++;
        if (r == -4) { p("[!]  "); p(fd.name); p(": arquivo de desfazer de outra versão do fix; mantido como está (use o NocturneFix mais novo).\r\n"); }
        else if (r > 0) { armas += r - gx_nset - gx_nfala; cens += gx_nset; falas += gx_nfala; cams += ca; falhas += fa; }
    } while (FindNextFileA(fh, &fd));
    FindClose(fh);
    if (silencioso) return;
    if (abertos) p("[!]  Alguns .POD estão em uso (jogo aberto?): feche o jogo e rode de novo.\r\n");
    if (erros) p("[!]  Erro de leitura/escrita em algum .POD: esses arquivos ficaram como estavam.\r\n");
    if (rest) { p("[ok] Sons de armas e reverb originais restaurados.\r\n"); return; }
    utoa((unsigned)armas, num); p("[ok] Sons remasterizados (armas e efeitos): "); p(num);
    if (falhas) { utoa((unsigned)falhas, num); p(" ("); p(num); p(" ignorados)"); }
    if (falas) { utoa((unsigned)falas, num); p(". Falas: "); p(num); }
    utoa((unsigned)cams, num); p(". Reverb: "); p(num); p(" câmeras em ");
    utoa((unsigned)cens, num); p(num); p(" cenários. Para voltar: NocturneFix --som-original\r\n");
}

/* ---------- áudio moderno: DSOAL + OpenAL Soft (recursos 103/104; licenças 105) ----------
   DirectSound3D/EAX em cima do OpenAL Soft: mixagem em 48 kHz com reamostragem bsinc24, reverb EAX,
   HRTF opcional para fone. O ini do jogo passa a usar o caminho de "hardware" (que o DSOAL oferece). */
static const u8 *res_get(int id, u32 *n) {
    HANDLE r = FindResourceA(0, (const char *)id, (const char *)10 /*RT_RCDATA*/);
    if (!r) return 0;
    *n = SizeofResource(0, r); return LockResource(LoadResource(0, r));
}
static int same_file(const char *path, const u8 *b, u32 n) {
    u32 cn; u8 *c = read_all(path, &cn); int r = c && cn == n && meq(c, b, n);
    if (c) VirtualFree(c, 0, 0x8000);
    return r;
}
static int is_wine(void) { return GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version") != 0; }
#define ALS_MARCA "# NocturneFix"
static const char ALS_CAIXAS[] = "[general]\r\n" ALS_MARCA ": OpenAL Soft do DSOAL (som do jogo). Som 3D para fone (HRTF): NocturneFix.exe --fone\r\n"
    "frequency=48000\r\nresampler=bsinc24\r\n";
static const char ALS_FONE[] = "[general]\r\n" ALS_MARCA ": OpenAL Soft do DSOAL (som do jogo). HRTF ligado (fone); para caixas de som: NocturneFix.exe --caixas\r\n"
    "frequency=48000\r\nresampler=bsinc24\r\nchannels=stereo\r\nstereo-mode=headphones\r\nstereo-encoding=hrtf\r\n";
static const char *const SNDK[3] = { "HwMixingEnabled", "AccelEnabled", "MaxSwLatency" };
static void audio_dsoal(const char *dir, const char *exe_path, const char *ini, int bw3) {
    static char dsd[700], drv[700], als[700], lic[700], bk[700], key[400], val[64];
    const u8 *D1, *D2, *LT; u32 n1, n2, nl; const char *exe = exe_path + slen(exe_path); HANDLE k; int i;
    while (exe > exe_path && exe[-1] != '\\' && exe[-1] != '/') exe--;
    if (!(D1 = res_get(103, &n1)) || !(D2 = res_get(104, &n2)) || !(LT = res_get(105, &nl))) { p("[!]  Pacote do DSOAL ausente.\r\n"); return; }
    scpy(dsd, dir); scat(dsd, "dsound.dll"); scpy(drv, dir); scat(drv, "dsoal-aldrv.dll"); scpy(als, dir); scat(als, "alsoft.ini");
    scpy(lic, dir); scat(lic, "DSOAL-LICENCAS.txt"); scpy(bk, dir); scat(bk, "nfsom-audio.ini");
    scpy(key, "Software\\Wine\\AppDefaults\\"); scat(key, exe); scat(key, "\\DllOverrides");
    if (som_original()) {
        u32 an; u8 *a;
        if (same_file(dsd, D1, n1)) DeleteFileA(dsd);
        if (same_file(drv, D2, n2)) DeleteFileA(drv);
        if ((a = read_all(als, &an))) { int nosso = contains(a, an, ALS_MARCA); VirtualFree(a, 0, 0x8000); if (nosso) DeleteFileA(als); }
        DeleteFileA(lic);
        if (exists(bk)) {
            for (i = 0; i < 3; i++) {
                GetPrivateProfileStringA("orig", SNDK[i], "-", val, sizeof val, bk);
                WritePrivateProfileStringA("Sound", SNDK[i], (val[0] == '-' && !val[1]) ? 0 : val, ini);
            }
            DeleteFileA(bk);
        }
        if (is_wine() && RegOpenKeyExA(HKCU, key, 0, 0xF003F, &k) == 0) { RegDeleteValueA(k, "dsound"); RegCloseKey(k); }
        p("[ok] Áudio original restaurado (DSOAL removido, ini de som como antes).\r\n");
        return;
    }
    if (exists(dsd) && !same_file(dsd, D1, n1)) { p("[!]  Já existe outro dsound.dll na pasta do jogo: DSOAL não instalado.\r\n"); return; }
    if (!write_all(dsd, D1, n1) || !write_all(drv, D2, n2)) {
        p("[!]  Não consegui gravar o DSOAL (jogo aberto?): áudio mantido.\r\n"); DeleteFileA(dsd); DeleteFileA(drv); return;
    }
    write_all(lic, LT, nl);
    {   u32 an; u8 *a = read_all(als, &an); int nosso = !a || contains(a, an, ALS_MARCA), fone;
        fone = has_arg("--fone") ? 1 : has_arg("--caixas") ? 0 : (a && contains(a, an, "stereo-encoding=hrtf"));
        if (a) VirtualFree(a, 0, 0x8000);
        if (nosso) write_all(als, (const u8 *)(fone ? ALS_FONE : ALS_CAIXAS), slen(fone ? ALS_FONE : ALS_CAIXAS));
        p("[ok] Áudio: DSOAL + OpenAL Soft (DirectSound3D/EAX, 48 kHz). ");
        if (!nosso) p("alsoft.ini próprio mantido.\r\n");
        else if (fone) p("HRTF para fone LIGADO (--caixas desliga).\r\n");
        else p("Usa fone? Rode com --fone para som 3D (HRTF).\r\n");
    }
    /* ini de som: guarda os valores de antes uma vez (para o --som-original) e liga o caminho de hardware */
    if (!exists(bk))
        for (i = 0; i < 3; i++) { GetPrivateProfileStringA("Sound", SNDK[i], "-", val, sizeof val, ini); WritePrivateProfileStringA("orig", SNDK[i], val, bk); }
    WritePrivateProfileStringA("Sound", bw3 ? "AccelEnabled" : "HwMixingEnabled", bw3 ? "2" : "1", ini);
    WritePrivateProfileStringA("Sound", "MaxSwLatency", "0.15", ini);
    if (is_wine() && RegCreateKeyExA(HKCU, key, 0, 0, 0, 0xF003F, 0, &k, 0) == 0) {
        RegSetValueExA(k, "dsound", 0, 1 /*REG_SZ*/, "native,builtin", 15); RegCloseKey(k);
        p("[ok] Wine: dsound nativo (DSOAL) para "); p(exe); p("\r\n");
    }
}

/* ---------- Blair Witch Vol. I-III ---------- */
static const char *const BWNOME[3] = { "Blair Witch Volume I - Rustin Parr", "Blair Witch Volume II - The Legend of Coffin Rock",
                                       "Blair Witch Volume III - The Elly Kedward Tale" };
static const char *const BWINI[3] = { "nocturne.ini", "nocturne.ini", "bw3.ini" };
/* procura o exe no pacote do BW (recurso 102): índice do volume, *st 0 = original, 1 = já corrigido; -1 se não é BW */
static int bw_which(const u8 *b, u32 n, int *st, const u8 **ent) {
    HANDLE r = FindResourceA(0, (const char *)102, (const char *)10 /*RT_RCDATA*/);
    const u8 *pk = r ? LockResource(LoadResource(0, r)) : 0; u32 cnt, k, q = 8, sz = r ? SizeofResource(0, r) : 0; u8 dig[32];
    if (!pk || sz < 8 || !meq(pk, (const u8 *)"NFD1", 4)) return -1;
    memcpy(&cnt, pk + 4, 4); sha256(b, n, dig);
    for (k = 0; k < cnt && k < 3; k++) {
        const u8 *e = pk + q; u32 dn; memcpy(&dn, e + 100, 4); q += 104 + dn; if (q > sz) return -1;
        if (meq(dig, e + 32, 32)) { *st = 0; *ent = e; return k; }
        if (meq(dig, e + 64, 32)) { *st = 1; *ent = e; return k; }
    }
    return -1;
}
static void fail_write(void);
static void bw_fix(const char *path, const u8 *b, u32 n, int k, int st, const u8 *e) {
    static char bak[620], dir[600], dll[620], dllo[640], ini[640], wx[12], hy[12]; u32 nn, dn, cn; u8 *nw, dig[32], *cur; int pick;
    scpy(dir, path); dirname_of(dir); scpy(bak, path); scat(bak, ".orig");
    p("[i]  "); p(BWNOME[k]); p("\r\n");
    if (st == 1) p("[ok] Executável já está corrigido / already patched.\r\n");
    else {
        memcpy(&nn, e + 96, 4); memcpy(&dn, e + 100, 4);
        if (!(nw = VirtualAlloc(0, nn + 16, 0x3000, 4))) { p("[x] Sem memória.\r\n"); pause_exit(1); }
        if (!undelta(b, n, e + 104, dn, nw, nn) || (sha256(nw, nn, dig), !meq(dig, e + 64, 32))) { p("[x] Erro interno no patch.\r\n"); pause_exit(1); }
        if (!exists(bak) && !write_all(bak, b, n)) fail_write();   /* b é sempre o original aqui */
        if (!write_all(path, nw, nn)) fail_write();
        p("[ok] Correções aplicadas (8 bits, timer/loadings, 60 FPS, menu até 1920x1200, fechar a janela, crash de som, som 3D no personagem). Backup: "); pa(bak); p("\r\n");
    }
    /* renderizador: tridx9 (variante BW) no lugar do tridx7.dll; original guardado como tridx7.dll.orig */
    scpy(dll, dir); scat(dll, "tridx7.dll"); scpy(dllo, dll); scat(dllo, ".orig");
    if (exists(dll) && !exists(dllo) && (cur = read_all(dll, &cn)) && !(cn == sizeof TRIDX9BW_DLL && meq(cur, TRIDX9BW_DLL, cn)))
        if (!CopyFileA(dll, dllo, 1)) fail_write();
    if (!write_all(dll, TRIDX9BW_DLL, sizeof TRIDX9BW_DLL)) fail_write();
    p("[ok] tridx7.dll -> renderizador Direct3D 9 (tridx9). Original: tridx7.dll.orig\r\n");
    /* ini do volume */
    pick = pick_res(RESBW, 9); utoa(RESBW[pick][0], wx); utoa(RESBW[pick][1], hy);
    scpy(ini, dir); scat(ini, "system"); CreateDirectoryA(ini, 0); scat(ini, "\\"); scat(ini, BWINI[k]);
    WritePrivateProfileStringA("Graphics", "useDirect3D", "1", ini);
    WritePrivateProfileStringA("Graphics", "rendererDLLPath", "tridx7.dll", ini);
    WritePrivateProfileStringA("Graphics", "gamePIXX", wx, ini);
    WritePrivateProfileStringA("Graphics", "gamePIXY", hy, ini);
    WritePrivateProfileStringA("Graphics", "gameBPP", "32", ini);
    WritePrivateProfileStringA("Graphics", "firstTimeFlag", "0", ini);
    p("[ok] "); p(BWINI[k]); p(": Direct3D 9, "); p(wx); p("x"); p(hy); p(" - mude em Options > Graphic options\r\n");
    pods_todos(dir, (char)('1' + k), 0);
    audio_dsoal(dir, path, ini, k == 2);
    configure_wine();
    p("\r\nPronto! Para desfazer, volte o exe e o tridx7.dll pelos arquivos .orig; o som, com --som-original.\r\n"
      "Done! To undo, restore the exe and tridx7.dll from the .orig files; the audio, with --som-original.\r\n");
    pause_exit(0);
}

/* ---------- versões ---------- */
#define NVER (sizeof VERSOES / sizeof VERSOES[0])
/* devolve índice da versão e *st = 0 original, 1 já corrigido; -1 se desconhecido */
static int which(const u8 *b, u32 n, int *st) {
    u8 dig[32]; unsigned i; sha256(b, n, dig);
    for (i = 0; i < NVER; i++) if (n == VERSOES[i].size) {
        if (meq(dig, VERSOES[i].sha_orig, 32)) { *st = 0; return i; }
        if (meq(dig, VERSOES[i].sha_patched, 32)) { *st = 1; return i; }
    }
    return -1;
}
static void fail_write(void) {
    p("[x] Não consegui gravar na pasta do jogo (jogo aberto? sem permissão?).\r\n"
      "    Feche o jogo ou execute como administrador / close the game or run as administrator.\r\n"); pause_exit(1);
}

void mainCRTStartup(void) {
    static char path[600], bak[620], v10[620], dir[600]; u8 *b, *o; u32 n, on, i; int v, st, ov, ost;
    out = GetStdHandle((DWORD)-11); SetConsoleOutputCP(65001);
    p("NocturneFix 1.9 - Nocturne (1999) + Blair Witch Vol. I-III (2000)\r\n"
      "  patch oficial 1.00.52 | crash 8 bits | timer/loadings | 60 FPS | Direct3D 9 até 1920x1200 | sons de armas\r\n\r\n");

    if (!locate(path)) { p("[x] nocturne.exe não encontrado / not found.\r\n"); pause_exit(1); }
    { static char full[600]; if (GetFullPathNameA(path, sizeof full, full, 0)) scpy(path, full); }
    p("[i]  "); pa(path); p("\r\n");
    if (!(b = read_all(path, &n))) { p("[x] Não consegui ler o arquivo / cannot read file.\r\n"); pause_exit(1); }
    scpy(dir, path); dirname_of(dir);
    scpy(bak, path); scat(bak, ".orig"); scpy(v10, path); scat(v10, ".v10");
    {   int bk, bst; const u8 *be;   /* Blair Witch? (exe atual, ou o backup .orig se o atual for de outra versão do fix) */
        if ((bk = bw_which(b, n, &bst, &be)) >= 0) bw_fix(path, b, n, bk, bst, be);
        if (which(b, n, &st) < 0 && exists(bak) && (o = read_all(bak, &on)) && (bk = bw_which(o, on, &bst, &be)) >= 0 && bst == 0) {
            p("[i]  Usando o backup .orig\r\n"); bw_fix(path, o, on, bk, 0, be);
        }
    }
    pods_todos(dir, 'N', 1);   /* desfaz antes de conferir os .POD do patch oficial por SHA-256 */
    v = which(b, n, &st);
    /* desconhecido: tenta o backup original */
    if (v < 0 && exists(bak) && (o = read_all(bak, &on)) && (ov = which(o, on, &ost)) >= 0) {
        p("[i]  Usando o backup nocturne.exe.orig\r\n"); b = o; n = on; v = ov; st = ost;
        if (!write_all(path, b, n)) fail_write();
    }
    /* corrigido por uma versão anterior do fix (ou na v1.0): desfaz as correções em memória e recomeça */
    if (v >= 0 && st == 1 && v != (int)NVER - 1) {
        const VERSAO *V = &VERSOES[v]; u8 dig[32];
        for (i = 0; i < V->count; i++) memcpy(b + V->p[i].off, V->p[i].o, V->p[i].len);
        sha256(b, n, dig);
        if (!meq(dig, V->sha_orig, 32)) { p("[x] Erro ao desfazer correções antigas.\r\n"); pause_exit(1); }
        p("[i]  Exe corrigido por versão anterior do fix: atualizando\r\n");
        st = 0; if (!write_all(path, b, n)) fail_write();
    }
    if (v < 0) {
        p("[x] Versão não suportada: use o nocturne.exe do CD v1.0 (inglês) ou com o patch oficial 1.00.52.\r\n"
          "    Unsupported version: use the original v1.0 (English) CD exe or the official 1.00.52 patch.\r\n");
        pause_exit(1);
    }
    if (st == 0 && !exists(bak) && !CopyFileA(path, bak, 1)) fail_write();
    if (st == 0 && v == 0) {
        p("[..] Aplicando o patch oficial 1.00.52 (Gathering of Developers, 2000)...\r\n");
        if (apply_official(dir, 0) && (o = read_all(path, &on)) && (ov = which(o, on, &ost)) == 1 && ost == 0) {
            b = o; n = on; v = 1;
            DeleteFileA(v10); MoveFileA(bak, v10); if (!CopyFileA(path, bak, 1)) fail_write();
            p("[ok] Jogo atualizado para a v1.00.52. Exe v1.0 original: "); pa(v10); p("\r\n");
        } else {
            p("[!]  Exe não atualizado para a 1.00.52: seguindo na v1.0.\r\n");
        }
    }
    if (st == 1) {
        p("[ok] Executável "); p(VERSOES[v].nome); p(" já está corrigido / already patched.\r\n");
        if (v == 1) { p("[..] Conferindo os arquivos do patch oficial 1.00.52 (atos instalados depois):\r\n"); apply_official(dir, 1); }
    } else {
        const VERSAO *V = &VERSOES[v]; u8 dig[32];
        for (i = 0; i < V->count; i++) {
            if (!meq(b + V->p[i].off, V->p[i].o, V->p[i].len)) { p("[x] Bytes inesperados.\r\n"); pause_exit(1); }
            memcpy(b + V->p[i].off, V->p[i].n, V->p[i].len);
        }
        sha256(b, n, dig);
        if (!meq(dig, V->sha_patched, 32)) { p("[x] Erro interno no patch.\r\n"); pause_exit(1); }
        if (!write_all(path, b, n)) fail_write();
        p("[ok] Correções aplicadas no exe "); p(V->nome); p(". Backup: "); pa(bak); p("\r\n");
    }
    configure_ini(path);
    pods_todos(dir, 'N', 0);
    {   static char ini[700]; scpy(ini, dir); scat(ini, "system\\nocturne.ini"); audio_dsoal(dir, path, ini, 0); }
    configure_wine();
    p("\r\nPronto! Para desfazer, troque nocturne.exe por nocturne.exe.orig; o som, com --som-original.\r\n"
      "Done! To undo, replace nocturne.exe with nocturne.exe.orig; the audio, with --som-original.\r\n");
    pause_exit(0);
}
