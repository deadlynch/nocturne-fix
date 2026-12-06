/*
 * tridx9.dll - renderizador Direct3D 9 para Nocturne (1999), substituto do tridx6/tridx7.dll (DirectX 6/7).
 * Mesma interface APIDLL* (37 exports, cdecl). Reimplementado a partir da análise do tridx7.dll.
 *  - vértices pré-transformados (D3DFVF 0x1c4) + DrawIndexedPrimitiveUP
 *  - texturas 8 bits + paleta (+ alfa opcional) -> A8R8G8B8, cache por nome
 *  - hold buffer (fundos pré-renderizados 640x480) -> superfície offscreen + StretchRect
 *  - master Z -> D3DFMT_D16_LOCKABLE + cópia pela CPU
 *  - tabela de linhas alocada dinamicamente (sem o limite de 1024 linhas do original)
 * Compilado com -DBW: variante para Blair Witch Vol. I-III (tridx7 com 53 exports: texturas BGRA/até 1024,
 * polyListTL, drawPolyList3, modo 2D "X", 4 modos de mistura; fundos 640x480 como no Nocturne).
 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <emmintrin.h>

#define API __cdecl
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;

/* ---------- CRT mínimo ---------- */
int _fltused = 0;
void *memset(void *d, int c, size_t n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }
static void *xalloc(u32 n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void xfree(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static int xstrcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (u8)*a - (u8)*b; }
static void xstrcpy(char *d, const char *s, int max) { while (--max > 0 && *s) *d++ = *s++; *d = 0; }

/* ---------- log ---------- */
static HANDLE g_log = INVALID_HANDLE_VALUE; static HMODULE g_self;
static void lg(const char *fmt, ...) {
    char b[512]; DWORD w; va_list ap;
    if (g_log == INVALID_HANDLE_VALUE) {
        char p[MAX_PATH]; int i;
        GetModuleFileNameA(g_self, p, MAX_PATH); i = lstrlenA(p);
        while (i > 0 && p[i-1] != '\\') i--; p[i] = 0; lstrcatA(p, "tridx9.log");
        g_log = CreateFileA(p, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
    }
    va_start(ap, fmt); wvsprintfA(b, fmt, ap); va_end(ap); lstrcatA(b, "\r\n");
    WriteFile(g_log, b, lstrlenA(b), &w, 0);
}

/* ---------- estado ---------- */
static IDirect3D9 *g_d3d; static IDirect3DDevice9 *g_dev;
static IDirect3DSurface9 *g_bb, *g_z, *g_hold;
/* melhorias (render.ini [Graphics]): d3d9Upscale, d3d9Aniso, d3d9VSync */
static IDirect3DTexture9 *g_holdtex, *g_rttex; static IDirect3DPixelShader9 *g_upps, *g_casps; static IDirect3DStateBlock9 *g_sb;
static int ini_upscale = 1, ini_aniso = 16, ini_vsync = 1, ini_sharpen = 50, g_maxaniso = 1, ini_trim = 1;
/* dispositivo perdido (alt-tab etc.) */
static D3DPRESENT_PARAMETERS g_pp; static int g_lost, ini_debugreset, dbg_nozrestore, dbg_nolockframe;
/* HUD em camada: o jogo desenha num buffer na RAM (cor marcadora = transparente); só o retângulo alterado sobe para a GPU */
#define HUDKEY 0x00FE01FDu
static int ini_hudoverlay = 1, g_hudmode;
/* master Z na GPU (StretchRect entre superfícies de profundidade); fallback: CPU com D16_LOCKABLE */
static int ini_zgpu = 1, g_zgpu; static IDirect3DSurface9 *g_mz[8]; static int g_mzvalid[8]; static u32 *g_hud; static IDirect3DTexture9 *g_hudtex; static IDirect3DStateBlock9 *g_hudsb; static DWORD g_lastdbg; static u8 *g_dummy;
static HWND g_hwnd; static int g_card;
static u32 g_cfg[35];                   /* ponteiros para variáveis do jogo (struct passada no init) */
#define CFG(i) ((int *)g_cfg[i])
static int W = 640, H = 480, BPP = 32;
static int *g_rows; static int *g_rows_saved; /* tabela de linhas do jogo e cópia */
static int g_inscene, g_framelocked, g_lockpending;
static int ini_masterZ, ini_hold, ini_premul, ini_direct, ini_automip;
static u16 *g_masterz[8]; static int g_zpitch;

/* vértices em lote */
#define MAXV 0x3e77
typedef struct { float x, y, z, rhw; u32 color, spec; float u, v; } TLV;
static TLV g_v[MAXV + 64]; static u16 g_idx[MAXV * 3 + 64]; static int g_nv, g_ni;
static int g_polylist_stamp; static int *g_vstamp, *g_vmap;   /* cache de vértices do drawPolyList */
#define MAXGAMEV 65536

/* texturas */
typedef struct { char name[64]; IDirect3DTexture9 *t; int size; } TEX;
#define MAXTEX 4096
static TEX g_tex[MAXTEX]; static int g_ntex;
static IDirect3DTexture9 *g_curtex; static IDirect3DTexture9 *g_boundtex;
static u8 *g_srcpix, *g_srcpal, *g_srcalpha; static int g_texsize = 64;
#ifdef BW
#define TEXMAX 1024
static u32 *g_srcbgra; static int g_cull = 1;
#else
#define TEXMAX 256
#endif
static u32 g_texbuf[TEXMAX * TEXMAX * 2];

/* estados (cache como o original) */
static u32 g_rsid[256], g_rsval[256], g_flags_prev = 0xffffffff;
static int g_bilinear_prev = -1, g_additive_prev = -1, g_mipfilt_prev = -1, g_zfar_prev = -1;
static float g_zscale = 1.0f; static int g_shade_fog, g_shade_spec;
#ifdef BW
static int g_fogr, g_fogg, g_fogb, g_tmb = 4, g_textured;   /* BW: alfa sempre MODULATE */
#else
static int g_fogr, g_fogg, g_fogb, g_tmb = 2, g_textured;
#endif
static u8 *g_coltab_rgb; static u16 *g_coltab16;

static void flush(void);
static int try_restore(void); static void set_lost(const char *onde); static int device_reset(void); static int lock_rows(IDirect3DSurface9 *s, int rows);

/* ---------- render states D3D7 -> D3D9 ---------- */
static void rs(u32 id, u32 val) {
    u32 k = id & 0xff;
    if (g_rsid[k] == id && g_rsval[k] == val) return;
    g_rsid[k] = id; g_rsval[k] = val;
    flush();
    if (!g_dev) return;
    switch (id) {
    case 7: case 8: case 9: case 14: case 15: case 16: case 19: case 20: case 22: case 23:
    case 24: case 25: case 26: case 27: case 28: case 29: case 34: case 35:
        IDirect3DDevice9_SetRenderState(g_dev, (D3DRENDERSTATETYPE)id, val); break;
    case 3: /* TEXTUREADDRESS */
        IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_ADDRESSU, val);
        IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_ADDRESSV, val); break;
    case 21: /* TEXTUREMAPBLEND: 2=MODULATE 4=MODULATEALPHA */
        g_tmb = val;
        if (g_textured) IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_ALPHAOP, val == 4 ? D3DTOP_MODULATE : D3DTOP_SELECTARG1);
        break;
    default: break; /* específicos do D3D7: ignorados */
    }
}
static void tss(u32 type, u32 val) {
    if (!g_dev) return;
    switch (type) {
    case 1: /* COLOROP: 1=DISABLE (sem textura), 4=MODULATE */
        g_textured = (val != 1);
        if (val == 1) {
            IDirect3DDevice9_SetTexture(g_dev, 0, 0); g_boundtex = 0;
            IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        } else {
            IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_ALPHAOP, g_tmb == 4 ? D3DTOP_MODULATE : D3DTOP_SELECTARG1);
        }
        break;
    case 16: IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MAGFILTER, val == 2 ? D3DTEXF_LINEAR : D3DTEXF_POINT); break;
    case 17:
        if (val == 2 && g_maxaniso > 1) {
            IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MAXANISOTROPY, g_maxaniso);
            IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC);
        } else IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MINFILTER, val == 2 ? D3DTEXF_LINEAR : D3DTEXF_POINT);
        break;
    case 18: IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MIPFILTER, val == 3 ? D3DTEXF_LINEAR : val == 2 ? D3DTEXF_POINT : D3DTEXF_NONE); break;
    }
}

/* ---------- lote de triângulos ---------- */
static void flush(void) {
    if (!g_inscene || !g_nv || !g_dev) { g_nv = g_ni = 0; return; }
    if (g_ni >= 3)
        IDirect3DDevice9_DrawIndexedPrimitiveUP(g_dev, D3DPT_TRIANGLELIST, 0, g_nv, g_ni / 3, g_idx, D3DFMT_INDEX16, g_v, sizeof(TLV));
    g_nv = g_ni = 0;
}

/* ---------- estados por flags do polígono (porte de 0x10003f10) ---------- */
static int g_fogval, g_fogspec;   /* DAT_10236908 / DAT_10240610 */
static int g_forceflags;   /* 1 = reaplica todos os estados no próximo polígono (início e após Reset) */
static void set_flags(u32 f) {
    u32 ch;
    if (g_srcalpha && (f & 1)) f |= 0x22;
    ch = g_forceflags ? 0xffffffffu : (f ^ g_flags_prev); g_forceflags = 0;
    if (*CFG(24) != g_bilinear_prev) {
        flush(); tss(16, *CFG(24) ? 2 : 1); tss(17, *CFG(24) ? 2 : 1); g_bilinear_prev = *CFG(24);
    }
#ifdef BW   /* porte de 0x10003ea0 (BW): SRCBLEND a cada polígono, 4 modos de DESTBLEND */
    rs(19, (f & 0x20) ? 5 : 2);
    if (*CFG(9) != g_additive_prev) {
        g_additive_prev = *CFG(9);
        switch (g_additive_prev) {
        case 0: rs(20, 6); break;
        case 1: rs(20, 2); if (ini_premul) rs(19, 2); break;
        case 2: rs(20, 3); break;
        case 3: rs(20, 4); break;
        }
    }
#else
    if (ch & 0x20) rs(19, (f & 0x20) ? 5 : 2);
    if (f & 0x20) f &= ~8u;
    if (*CFG(9) != g_additive_prev) {
        g_additive_prev = *CFG(9);
        if (g_additive_prev == 0) { rs(20, 6); if (ini_premul) rs(19, 5); }
        else if (g_additive_prev == 1) { rs(20, 2); if (ini_premul) rs(19, 2); }
    }
#endif
    if (ch & 1) { flush(); if (!(f & 1)) { tss(1, 1); } else g_boundtex = (IDirect3DTexture9 *)1; }
    if ((f & 1) && g_curtex != g_boundtex) {
        flush(); g_boundtex = g_curtex;
        tss(1, 4); tss(16, *CFG(24) ? 2 : 1); tss(17, *CFG(24) ? 2 : 1); tss(18, *CFG(27) ? 3 : 1);
        IDirect3DDevice9_SetTexture(g_dev, 0, (IDirect3DBaseTexture9 *)g_curtex);
    }
    if (*CFG(27) != g_mipfilt_prev) { g_mipfilt_prev = *CFG(27); flush(); tss(18, g_mipfilt_prev ? 3 : 1); }
    if (ch & 2) {
#ifdef BW
        if (f & 2) { rs(27, 1); rs(15, 1); } else { rs(27, 0); rs(15, 0); }
#else
        if (f & 2) { rs(27, 1); rs(15, 1); rs(21, 4); } else { rs(27, 0); rs(15, 0); rs(21, 2); }
#endif
        if (f & 1) tss(1, 4);
    }
    if (ch & 4) rs(9, (f & 4) ? 2 : 1);
    if (ch & 8) rs(28, (f & 8) ? 1 : 0);
    if (ch & 0xc0) {
        if (!(f & 0xc0)) { rs(7, 0); rs(14, 0); rs(23, 8); }
        else if ((f & 0xc0) == 0xc0) { rs(7, 1); rs(14, 1); rs(23, 4); }
        else if (f & 0x40) { rs(7, 1); rs(14, 0); rs(23, 4); }
        else { rs(7, 1); rs(14, 1); rs(23, 8); }
    }
    g_flags_prev = f;
    if (*CFG(20) != g_zfar_prev) {
        g_zfar_prev = *CFG(20);
        g_zscale = (*CFG(26) == 0) ? 256.0f / (float)g_zfar_prev : 1.0f / (float)g_zfar_prev;
    }
    if (!(f & 0x10)) { g_fogval = 0xff; g_fogspec = 0; }
    else {
        g_fogval = (*CFG(10) - 0x100) >> 4; g_fogspec = 0;
        if (g_fogval > 0xff) { g_fogspec = g_fogval - 0x100; if (g_fogspec > 0xff) g_fogspec = 0xff; g_fogval = 0xff; }
    }
}

/* ---------- conversão de vértice do jogo (48 bytes) -> TLV (porte de 0x100044b0) ---------- */
typedef struct { int pad0, pad1, z, pad3, sx, sy, u, v, r, g, b, a; } GV;   /* offsets 0x00..0x2c */
static void conv(const GV *gv, TLV *o, u32 f, int zmax) {
    float zf = (float)gv->z; int alpha = 0xff, fv, fs;
    o->x = (float)gv->sx * (1.0f / 65536.0f);
    o->y = (float)gv->sy * (1.0f / 65536.0f);
    if (ini_hold) { o->x *= (float)W / 640.0f; o->y *= (float)H / 480.0f; }
    o->rhw = (float)zmax / zf;
    if (f & 8) alpha = 0xff - (gv->a >> 8);
    fv = g_fogval; fs = g_fogspec;
    if (f & 4) {
        if (!(f & 0x200)) {
            fs = 0; fv = (gv->r - 0x100) >> 4;
            if (fv > 0xff) { fs = fv - 0x100; if (fs > 0xff) fs = 0xff; fv = 0xff; }
        } else { fs = 0; fv = 0xff; }
    }
    if (!(f & 1)) {
        u32 c;
        if (!(f & 0x200)) {
            u32 idx = (f & 4) ? ((u32)gv->u & 0xff0000) >> 16 : (u32)(*CFG(12) & 0xff);
            const u8 *p = g_coltab_rgb ? g_coltab_rgb + idx * 3 : (const u8 *)"\0\0\0";
            c = 0xff000000u | (u32)p[0] << 16 | (u32)p[1] << 8 | p[2];
        } else c = (((u32)gv->r & 0xffffff00u) << 8) | ((u32)gv->g & 0xffffff00u) | ((u32)gv->b >> 8) | 0xff000000u;
        o->color = c; o->spec = (u32)alpha << 24;
    } else {
        int a = (f & 0x100) ? (gv->a >> 8) : *CFG(11);
        o->spec = (u32)alpha << 24 | (u32)fs << 16 | (u32)fs << 8 | (u32)fs;
        if (!(f & 0x200)) {
            if (ini_premul && *CFG(9) == 1) { int m = (a * fv) >> 8; o->color = 0xff000000u | (u32)m << 16 | (u32)m << 8 | (u32)m; }
            else o->color = (u32)a << 24 | (u32)fv << 16 | (u32)fv << 8 | (u32)fv;
        } else o->color = (((u32)gv->r & 0xffffff00u) << 8) | ((u32)gv->g & 0xffffff00u) | ((u32)gv->b >> 8) | (u32)a << 24;
    }
    if (*CFG(26) == 0) { float l = zf * g_zscale; if (l < 1.0f) l = 1.0f; if (l > 256.0f) l = 256.0f; o->z = 1.0f - 1.0f / l; }
    else { o->z = zf * g_zscale; if (o->z > 1.0f) o->z = 1.0f; }
    o->u = (float)gv->u * (1.0f / 16777216.0f);
    o->v = (float)gv->v * (1.0f / 16777216.0f);
    (void)fv;
}

/* ---------- polígonos ---------- */
int API APIDLLdrawPolygon2(int **vl, int n, u32 f) {
    int i, zmax;
    if (!g_inscene || n < 3) return 0;
    if (g_nv + n > MAXV || g_ni + (n - 2) * 3 > MAXV * 3) flush();
    set_flags(f);
    zmax = ((GV *)vl[0])->z;
    for (i = 1; i < n; i++) if (((GV *)vl[i])->z > zmax) zmax = ((GV *)vl[i])->z;
    for (i = 0; i < n; i++) conv((GV *)vl[i], &g_v[g_nv + i], f, zmax);
    for (i = 0; i < n - 2; i++) { g_idx[g_ni++] = (u16)g_nv; g_idx[g_ni++] = (u16)(g_nv + 1 + i); g_idx[g_ni++] = (u16)(g_nv + 2 + i); }
    g_nv += n;
    return 1;
}
int API APIDLLdrawPolygon(u8 *v, int n, u32 f) {
    int *vl[64], i; if (n > 64) n = 64;
    for (i = 0; i < n; i++) vl[i] = (int *)(v + i * 0x30);
    return APIDLLdrawPolygon2(vl, n, f);
}
/* vértice indexado com cache por quadro (porte de 0x10005010) */
static u16 pl_vert(int gi, int u, int v, u8 *base, u32 f) {
    GV *gv = (GV *)(base + gi * 0x30);
    if ((u32)gi >= MAXGAMEV) gi = 0;
    if (g_vstamp[gi] == g_polylist_stamp) {
        if (gv->u == u && gv->v == v) return (u16)g_vmap[gi];
        gv->u = u; gv->v = v;
        if (g_nv >= MAXV) return 0;
        g_v[g_nv] = g_v[g_vmap[gi]];
        g_v[g_nv].u = (float)u * (1.0f / 16777216.0f); g_v[g_nv].v = (float)v * (1.0f / 16777216.0f);
        g_vmap[gi] = g_nv++;
        return (u16)g_vmap[gi];
    }
    g_vstamp[gi] = g_polylist_stamp; g_vmap[gi] = g_nv;
    gv->u = u; gv->v = v;
    if (g_nv >= MAXV) return 0;
    conv(gv, &g_v[g_nv++], f, 0x100);
    return (u16)g_vmap[gi];
}
int API APIDLLdrawPolyList(u8 *verts, int **polys, int n, u32 f) {
    int i, k;
    if (!g_inscene) return 0;
    flush(); set_flags(f); g_polylist_stamp++;
    for (i = 0; i < n; i++) {
        int *p = polys[i], cnt = p[1];
        int *e0 = p + 6;                   /* +0x18: {indice, u, v} */
        for (k = 0; k < cnt - 2; k++) {
            int *e1 = p + 9 + k * 3, *e2 = p + 12 + k * 3;
            if (g_ni + 3 > MAXV * 3 || g_nv + 3 > MAXV) { flush(); g_polylist_stamp++; }
            g_idx[g_ni++] = pl_vert(e0[0], e0[1], e0[2], verts, f);
            g_idx[g_ni++] = pl_vert(e1[0], e1[1], e1[2], verts, f);
            g_idx[g_ni++] = pl_vert(e2[0], e2[1], e2[2], verts, f);
        }
    }
    flush();
    return 1;
}
int API APIDLLdrawPolyList2(u8 *verts, u16 **polys, int n, u32 f) {
    int i;
    if (!g_inscene) return 0;
    flush(); set_flags(f); g_polylist_stamp++;
    for (i = 0; i < n; i++) {
        u16 *p = polys[i];
        if (g_ni + 3 > MAXV * 3 || g_nv + 3 > MAXV) { flush(); g_polylist_stamp++; }
        g_idx[g_ni++] = pl_vert(p[0], p[3] << 8, p[6] << 8, verts, f);
        g_idx[g_ni++] = pl_vert(p[1], p[4] << 8, p[7] << 8, verts, f);
        g_idx[g_ni++] = pl_vert(p[2], p[5] << 8, p[8] << 8, verts, f);
    }
    flush();
    return 1;
}

/* ---------- texturas ---------- */
/* g_texbuf (nível 0, size x size, A8R8G8B8) -> todos os níveis da textura */
static void tex_levels(IDirect3DTexture9 *t, int size) {
    int lv = 0, s; u32 *src = g_texbuf;
    for (s = size; s >= 1; s >>= 1, lv++) {
        D3DLOCKED_RECT lr; int y;
        if (lv >= (int)IDirect3DTexture9_GetLevelCount(t)) break;
        if (FAILED(IDirect3DTexture9_LockRect(t, lv, &lr, 0, 0))) break;
        for (y = 0; y < s; y++) memcpy((u8 *)lr.pBits + y * lr.Pitch, src + y * s, s * 4);
        IDirect3DTexture9_UnlockRect(t, lv);
        if (s > 1) {   /* próximo nível: média 2x2 */
            u32 *dst = src + s * s; int h = s / 2, x;
            for (y = 0; y < h; y++) for (x = 0; x < h; x++) {
                u32 a = src[(2*y)*s + 2*x], b = src[(2*y)*s + 2*x+1], c = src[(2*y+1)*s + 2*x], d = src[(2*y+1)*s + 2*x+1];
                u32 r = 0; int sh;
                for (sh = 0; sh < 32; sh += 8) r |= ((((a >> sh) & 255) + ((b >> sh) & 255) + ((c >> sh) & 255) + ((d >> sh) & 255)) / 4) << sh;
                dst[y * h + x] = r;
            }
            if (dst + h * h > g_texbuf + sizeof g_texbuf / 4) break;
            src = dst;
        }
    }
}
static void tex_upload(IDirect3DTexture9 *t, int size) {
    u32 pal[256]; int i, n = size * size;
#ifdef BW
    if (g_srcbgra) { memcpy(g_texbuf, g_srcbgra, n * 4); tex_levels(t, size); return; }   /* BGRA 32 bits: cópia direta */
#endif
    for (i = 0; i < 256; i++) pal[i] = (u32)g_srcpal[i*3] << 16 | (u32)g_srcpal[i*3+1] << 8 | g_srcpal[i*3+2];
    if (!g_srcalpha) for (i = 0; i < n; i++) { u32 c = pal[g_srcpix[i]]; g_texbuf[i] = c ? (c | 0xff000000u) : 0; }
    else for (i = 0; i < n; i++) g_texbuf[i] = pal[g_srcpix[i]] | (u32)g_srcalpha[i] << 24;
    tex_levels(t, size);
}
static TEX *tex_find(const char *name) { int i; for (i = 0; i < g_ntex; i++) if (!xstrcmp(g_tex[i].name, name)) return &g_tex[i]; return 0; }
static TEX *tex_get(u8 *obj, int size, int force) {
    const char *name = (const char *)(obj + 8); TEX *t = tex_find(name);
#ifdef BW   /* o BW passa o tamanho em cfg[18] (32..1024), não no parâmetro */
    { int c = *CFG(18); if (c >= 8 && c <= TEXMAX && !(c & (c - 1))) size = c; else size = g_texsize; }
#endif
    if (size < 8 || size > TEXMAX) size = g_texsize;
    if (t && t->size != size) { IDirect3DTexture9_Release(t->t); t->t = 0; }
    if (!t) { if (g_ntex >= MAXTEX) t = &g_tex[0]; else t = &g_tex[g_ntex++]; if (t->t) IDirect3DTexture9_Release(t->t); t->t = 0; xstrcpy(t->name, name, 64); }
    if (!t->t) {
        if (FAILED(IDirect3DDevice9_CreateTexture(g_dev, size, size, 0, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &t->t, 0))) { lg("CreateTexture %d falhou", size); return 0; }
        t->size = size; force = 1;
    }
#ifdef BW
    if (force && (g_srcbgra || (g_srcpix && g_srcpal))) tex_upload(t->t, size);
#else
    if (force && g_srcpix && g_srcpal) tex_upload(t->t, size);
#endif
    return t;
}
int API APIDLLselectTexture(u8 *obj, int size, u8 *pix, u8 *pal, u8 *alpha) {
    TEX *t;
#ifdef BW
    g_srcbgra = 0;
#endif
    g_srcpix = pix; g_srcpal = pal; g_srcalpha = alpha; g_texsize = size;
    if (!g_dev) return 0;
    t = tex_get(obj, size, 0); g_curtex = t ? t->t : 0; return 1;
}
int API APIDLLupdateTexture(u8 *obj, int size, u8 *pix, u8 *pal, u8 *alpha) {
    TEX *t;
#ifdef BW
    g_srcbgra = 0;
#endif
    g_srcpix = pix; g_srcpal = pal; g_srcalpha = alpha; g_texsize = size;
    if (!g_dev) return 0;
    flush(); t = tex_get(obj, size, 1); (void)t; return 1;
}
static void tex_release_all(void) { int i; for (i = 0; i < g_ntex; i++) if (g_tex[i].t) { IDirect3DTexture9_Release(g_tex[i].t); g_tex[i].t = 0; } g_ntex = 0; g_curtex = g_boundtex = 0; }
int API APIDLLsetMipMapLevel(void) { return 1; }

/* ---------- cena / quadro ---------- */
int API APIDLLbeginScene(void) {
    if (g_inscene || !g_dev) return 0;
    if (g_lost && !try_restore()) return 0;
    if (FAILED(IDirect3DDevice9_BeginScene(g_dev))) return 0;
    g_inscene = 1; return 1;
}
int API APIDLLendScene(void) {
    if (!g_inscene) return 0;
    flush(); g_inscene = 0;
    return SUCCEEDED(IDirect3DDevice9_EndScene(g_dev));
}
int API APIDLLsync(void) { flush(); return 1; }
int API APIDLLtoggle(void) {
    HRESULT hr;
    if (!g_dev || g_framelocked) return 1;
    if (g_inscene) APIDLLendScene();
    if (g_lost) { try_restore(); return 1; }
    hr = IDirect3DDevice9_Present(g_dev, 0, 0, 0, 0);
    if (hr == D3DERR_DEVICELOST) set_lost("Present");
    else if (ini_debugreset > 0) {   /* teste: força o caminho de Reset a cada N segundos */
        DWORD t = GetTickCount();
        if (!g_lastdbg) g_lastdbg = t;
        if (t - g_lastdbg >= (DWORD)ini_debugreset * 1000) { g_lastdbg = t; lg("reset de teste"); if (!device_reset()) set_lost("reset de teste"); }
    }
    return 1;
}
int API APIDLLclear(void) {
    if (!g_dev) return 0;
    if (!g_inscene) { IDirect3DDevice9_Clear(g_dev, 0, 0, D3DCLEAR_TARGET, 0, 1.0f, 0); return 1; }
    {   /* como o original: polígono de tela cheia no plano de fundo */
        int v[4][12], *vl[4], i, saved = *CFG(12);
        memset(v, 0, sizeof v);
        for (i = 0; i < 4; i++) { v[i][2] = *CFG(20); vl[i] = v[i]; }
        v[1][4] = v[2][4] = (ini_hold ? 640 : W) << 16;
        v[2][5] = v[3][5] = (ini_hold ? 480 : H) << 16;
        *CFG(12) = 0;
        APIDLLdrawPolygon2(vl, 4, 0x10);
        *CFG(12) = saved; (void)saved;
    }
    return 1;
}
int API APIDLLclearZBuffer(void) { if (g_dev) { flush(); IDirect3DDevice9_Clear(g_dev, 0, 0, D3DCLEAR_ZBUFFER, 0, 1.0f, 0); } return 1; }
int API APIDLLclearZBox(int x0, int y0, int x1, int y1) {
    D3DRECT r; if (!g_dev) return 1;
    r.x1 = x0; r.y1 = y0; r.x2 = x1 + 1; r.y2 = y1 + 1; flush();
    IDirect3DDevice9_Clear(g_dev, 1, &r, D3DCLEAR_ZBUFFER, 0, 1.0f, 0); return 1;
}
int API APIDLLsetFogColor(int r, int g, int b) {
    g_fogr = r; g_fogg = g; g_fogb = b;
    if (g_dev) { flush(); g_rsid[34] = 0; rs(34, (u32)r << 16 | (u32)g << 8 | (u32)b); }
    return 1;
}

/* master Z: Z de 16 bits travável, salvo/restaurado pela CPU */
int API APIDLLmasterZBuffer(int i) {
    D3DLOCKED_RECT lr; int y;
    if (i < 0 || i >= ini_masterZ || !g_z || g_lost) return 0;
    if (g_zgpu) {
        int was = g_inscene;
        if (was) APIDLLendScene();
        g_mzvalid[i] = SUCCEEDED(IDirect3DDevice9_StretchRect(g_dev, g_z, 0, g_mz[i], 0, D3DTEXF_NONE));
        if (was) APIDLLbeginScene();
        return 1;
    }
    if (!g_masterz[i]) return 0;
    flush();
    if (FAILED(IDirect3DSurface9_LockRect(g_z, &lr, 0, D3DLOCK_READONLY))) { lg("lock Z (master) falhou"); return 0; }
    for (y = 0; y < H; y++) memcpy(g_masterz[i] + y * W, (u8 *)lr.pBits + y * lr.Pitch, W * 2);
    IDirect3DSurface9_UnlockRect(g_z);
    return 1;
}
int API APIDLLrestoreZBuffer(int i, int x0, int y0, int x1, int y1) {
    D3DLOCKED_RECT lr; RECT rc; int y, w;
    if (i < 0 || i >= ini_masterZ || !g_z || g_lost) return 0;
    if (dbg_nozrestore) return 1;
    if (g_zgpu) {   /* restaura a tela inteira (o jogo sempre pede a tela inteira) */
        int was = g_inscene;
        if (was) APIDLLendScene();
        if (g_mzvalid[i]) IDirect3DDevice9_StretchRect(g_dev, g_mz[i], 0, g_z, 0, D3DTEXF_NONE);
        else IDirect3DDevice9_Clear(g_dev, 0, 0, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);   /* master perdido (Reset): até a próxima câmera */
        if (was) APIDLLbeginScene();
        return 1;
    }
    if (!g_masterz[i]) return 0;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 >= W) x1 = W - 1; if (y1 >= H) y1 = H - 1;
    if (x1 < x0 || y1 < y0) return 1;
    rc.left = x0; rc.top = y0; rc.right = x1 + 1; rc.bottom = y1 + 1; w = (x1 - x0 + 1) * 2;
    flush();
    if (FAILED(IDirect3DSurface9_LockRect(g_z, &lr, &rc, 0))) { lg("lock Z (restore) falhou"); return 0; }
    for (y = y0; y <= y1; y++) memcpy((u8 *)lr.pBits + (y - y0) * lr.Pitch, g_masterz[i] + y * W + x0, w);
    IDirect3DSurface9_UnlockRect(g_z);
    return 1;
}

/* acesso direto da CPU à tela (HUD) e ao hold buffer (fundos) */
static int lock_rows(IDirect3DSurface9 *s, int rows) {
    D3DLOCKED_RECT lr; int i;
    if (g_lost || !s || FAILED(IDirect3DSurface9_LockRect(s, &lr, 0, 0))) {
        if (!g_dummy) return 0;   /* perdido: o jogo escreve num buffer descartável */
        for (i = 0; i < H; i++) g_rows[i] = (int)(g_dummy + (i < rows ? i : rows - 1) * W * 4);
        return 2;
    }
    for (i = 0; i < H; i++) g_rows[i] = (int)((u8 *)lr.pBits + (i < rows ? i : rows - 1) * lr.Pitch);
    return 1;
}
static int g_rowsdummy;
static void unlock_rows(IDirect3DSurface9 *s) { int i; for (i = 0; i < H; i++) g_rows[i] = g_rows_saved[i]; if (s && !g_rowsdummy) IDirect3DSurface9_UnlockRect(s); g_rowsdummy = 0; }
/* linha inteira ainda com a cor marcadora? (4 pixels por vez, SSE2) */
static int hud_row_clean(const u32 *r) {
    const __m128i key = _mm_set1_epi32((int)HUDKEY), msk = _mm_set1_epi32(0x00ffffff);
    int x = 0;
    for (; x + 4 <= W; x += 4) {
        __m128i v = _mm_and_si128(_mm_loadu_si128((const __m128i *)(r + x)), msk);
        if (_mm_movemask_epi8(_mm_cmpeq_epi32(v, key)) != 0xffff) return 0;
    }
    for (; x < W; x++) if ((r[x] & 0x00ffffffu) != HUDKEY) return 0;
    return 1;
}
static void hud_compose(void) {
    int x, y, x0 = W, x1 = -1, y0 = H, y1 = -1;
    for (y = 0; y < H; y++) {
        const u32 *r = g_hud + y * W; int a = -1, b = -1;
        if (hud_row_clean(r)) continue;
        for (x = 0; x < W; x++) if ((r[x] & 0x00ffffffu) != HUDKEY) { a = x; break; }
        for (x = W - 1; x >= a; x--) if ((r[x] & 0x00ffffffu) != HUDKEY) { b = x; break; }
        if (a < x0) x0 = a; if (b > x1) x1 = b; if (y < y0) y0 = y; y1 = y;
    }
    if (x1 < 0) return;   /* nada desenhado neste quadro */
    {   D3DLOCKED_RECT lr; RECT rc; rc.left = x0; rc.top = y0; rc.right = x1 + 1; rc.bottom = y1 + 1;
        if (SUCCEEDED(IDirect3DTexture9_LockRect(g_hudtex, 0, &lr, &rc, 0))) {
            for (y = y0; y <= y1; y++) {
                u32 *src = g_hud + y * W, *dst = (u32 *)((u8 *)lr.pBits + (y - y0) * lr.Pitch);
                for (x = x0; x <= x1; x++) {
                    u32 c = src[x] & 0x00ffffffu;
                    if (c == HUDKEY) dst[x - x0] = 0;
                    else if ((c ^ HUDKEY) == 0x00ff00u) dst[x - x0] = 0xff1eef1eu;   /* cursor desenhado com XOR verde (sobre fundo escuro) */
                    else dst[x - x0] = c | 0xff000000u;
                    src[x] = HUDKEY;
                }
            }
            IDirect3DTexture9_UnlockRect(g_hudtex, 0);
        }
    }
    if (g_lost || !g_hudsb) return;
    {   float u0 = (float)x0 / W, v0 = (float)y0 / H, u1 = (float)(x1 + 1) / W, v1 = (float)(y1 + 1) / H;
        struct { float x, y, z, rhw, u, v; } q[4] = {
            { x0 - 0.5f, y0 - 0.5f, 0, 1, u0, v0 }, { x1 + 0.5f, y0 - 0.5f, 0, 1, u1, v0 },
            { x0 - 0.5f, y1 + 0.5f, 0, 1, u0, v1 }, { x1 + 0.5f, y1 + 0.5f, 0, 1, u1, v1 } };
        if (FAILED(IDirect3DDevice9_BeginScene(g_dev))) return;
        IDirect3DStateBlock9_Capture(g_hudsb);
        IDirect3DDevice9_SetPixelShader(g_dev, 0);
        IDirect3DDevice9_SetFVF(g_dev, D3DFVF_XYZRHW | D3DFVF_TEX1);
        IDirect3DDevice9_SetTexture(g_dev, 0, (IDirect3DBaseTexture9 *)g_hudtex);
        IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ZENABLE, FALSE);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ZWRITEENABLE, FALSE);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ALPHABLENDENABLE, FALSE);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ALPHATESTENABLE, TRUE);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ALPHAREF, 0x80);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_FOGENABLE, FALSE);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_CULLMODE, D3DCULL_NONE);
        IDirect3DDevice9_DrawPrimitiveUP(g_dev, D3DPT_TRIANGLESTRIP, 2, q, sizeof q[0]);
        IDirect3DStateBlock9_Apply(g_hudsb);
        IDirect3DDevice9_EndScene(g_dev);
    }
}
int API APIDLLlockFrame(void) {
    if (g_inscene) APIDLLendScene();
    if (g_framelocked) return 1;
    if (g_hud && g_hudtex) {   /* HUD em camada: sem ler a GPU */
        int i; for (i = 0; i < H; i++) g_rows[i] = (int)(g_hud + i * W);
        g_hudmode = 1; g_framelocked = 1; return 1;
    }
    if (g_lost) try_restore();
    if (dbg_nolockframe) { int i; for (i = 0; i < H; i++) g_rows[i] = (int)(g_dummy + i * W * 4); g_rowsdummy = 1; g_framelocked = 1; return 1; }
    {   int r = lock_rows(g_bb, H); if (!r) return 0; g_rowsdummy = (r == 2); }
    g_framelocked = 1; return 1;
}
int API APIDLLunlockFrame(void) {
    if (!g_framelocked) return 0;
    if (g_hudmode) {
        int i; for (i = 0; i < H; i++) g_rows[i] = g_rows_saved[i];
        g_framelocked = 0; g_hudmode = 0;
        if (g_dev) hud_compose();
        return 1;
    }
    g_framelocked = 0; unlock_rows(g_bb); return 1;
}
/* fundo pré-renderizado 640x480 -> tela inteira com bicúbico Catmull-Rom (pixel shader) */
static void draw_upscaled_hold(void) {
    struct { float x, y, z, rhw, u, v; } q[4] = {
        { -0.5f, -0.5f, 0, 1, 0, 0 }, { W - 0.5f, -0.5f, 0, 1, 1, 0 },
        { -0.5f, H - 0.5f, 0, 1, 0, 1 }, { W - 0.5f, H - 0.5f, 0, 1, 1, 1 } };
    float c0[4] = { 1.0f / 640.0f, 1.0f / 480.0f, 640.0f, 480.0f };
    /* os fundos pré-renderizados do jogo têm linhas/colunas defeituosas nas 2 bordas de cada lado (pretas, ou claras
       como a penúltima coluna da direita e a 2ª linha do topo em algumas cenas); ampliadas viram faixas de ~3 px.
       O filtro repete o pixel vizinho no lugar (sem esticar a imagem, para não desalinhar fundo, personagens e
       máscaras de profundidade). render.ini d3d9TrimEdges=0 desliga. */
    float c2[4] = { 2.0f, 2.0f, 637.0f, 477.0f };
    if (!ini_trim) { c2[0] = c2[1] = 0.0f; c2[2] = 639.0f; c2[3] = 479.0f; }
    int began = 0;
    if (!g_inscene) { if (FAILED(IDirect3DDevice9_BeginScene(g_dev))) return; began = 1; }
    IDirect3DStateBlock9_Capture(g_sb);
    if (g_casps && g_rttex) { IDirect3DSurface9 *rt; IDirect3DTexture9_GetSurfaceLevel(g_rttex, 0, &rt); IDirect3DDevice9_SetRenderTarget(g_dev, 0, rt); IDirect3DSurface9_Release(rt); }
    else IDirect3DDevice9_SetRenderTarget(g_dev, 0, g_bb);
    IDirect3DDevice9_SetFVF(g_dev, D3DFVF_XYZRHW | D3DFVF_TEX1);
    IDirect3DDevice9_SetPixelShader(g_dev, g_upps);
    IDirect3DDevice9_SetPixelShaderConstantF(g_dev, 0, c0, 1);
    IDirect3DDevice9_SetPixelShaderConstantF(g_dev, 2, c2, 1);
    IDirect3DDevice9_SetTexture(g_dev, 0, (IDirect3DBaseTexture9 *)g_holdtex);
    IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ZENABLE, FALSE);
    IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ZWRITEENABLE, FALSE);
    IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ALPHABLENDENABLE, FALSE);
    IDirect3DDevice9_SetRenderState(g_dev, D3DRS_ALPHATESTENABLE, FALSE);
    IDirect3DDevice9_SetRenderState(g_dev, D3DRS_FOGENABLE, FALSE);
    IDirect3DDevice9_SetRenderState(g_dev, D3DRS_CULLMODE, D3DCULL_NONE);
    IDirect3DDevice9_DrawPrimitiveUP(g_dev, D3DPT_TRIANGLESTRIP, 2, q, sizeof q[0]);
    if (g_casps && g_rttex) {   /* 2ª passada: nitidez adaptativa, imagem ampliada -> backbuffer */
        float c1[4] = { 1.0f / W, 1.0f / H, (float)W, (float)H }, c2[4] = { ini_sharpen / 100.0f, 0, 0, 0 };
        IDirect3DDevice9_SetRenderTarget(g_dev, 0, g_bb);
        IDirect3DDevice9_SetPixelShader(g_dev, g_casps);
        IDirect3DDevice9_SetPixelShaderConstantF(g_dev, 0, c1, 1);
        IDirect3DDevice9_SetPixelShaderConstantF(g_dev, 1, c2, 1);
        IDirect3DDevice9_SetTexture(g_dev, 0, (IDirect3DBaseTexture9 *)g_rttex);
        IDirect3DDevice9_DrawPrimitiveUP(g_dev, D3DPT_TRIANGLESTRIP, 2, q, sizeof q[0]);
    }
    IDirect3DStateBlock9_Apply(g_sb);
    if (began) IDirect3DDevice9_EndScene(g_dev);
}
int API APIDLLlockHoldBuffer(void) {
    if (g_lost) try_restore();
#define HOLDROWS 480
    if (g_lost) { int r = lock_rows(0, HOLDROWS); g_rowsdummy = 1; return r ? 1 : 0; }
    if (g_holdtex) {
        D3DLOCKED_RECT lr; int i;
        if (FAILED(IDirect3DTexture9_LockRect(g_holdtex, 0, &lr, 0, 0))) return 0;
        for (i = 0; i < H; i++) g_rows[i] = (int)((u8 *)lr.pBits + (i < 480 ? i : 479) * lr.Pitch);
        return 1;
    }
    return lock_rows(g_hold, HOLDROWS);
}
int API APIDLLunlockHoldBuffer(void) {
    if (g_rowsdummy) { unlock_rows(0); return 1; }
    if (g_holdtex) {
        int i; for (i = 0; i < H; i++) g_rows[i] = g_rows_saved[i];
        IDirect3DTexture9_UnlockRect(g_holdtex, 0);
        if (g_dev && g_bb) draw_upscaled_hold();
        return 1;
    }
    unlock_rows(g_hold);
    if (!g_dev || !g_hold || !g_bb) return 0;
    IDirect3DDevice9_StretchRect(g_dev, g_hold, 0, g_bb, 0, D3DTEXF_LINEAR);
    return 1;
}

/* compila o shader em tempo de execução (d3dcompiler_47 do Windows 10+/Wine); sem ele, volta ao StretchRect */
typedef struct { struct { void *qi, *ar; ULONG (__stdcall *Release)(void *); void *(__stdcall *Ptr)(void *); SIZE_T (__stdcall *Size)(void *); } *v; } D3DBLOBX;
typedef HRESULT (__stdcall *PD3DCOMPILE)(const void *, SIZE_T, const char *, const void *, void *, const char *, const char *, UINT, UINT, D3DBLOBX **, D3DBLOBX **);
static const char UPSCALE_HLSL[] =
    "sampler s0 : register(s0); float4 ts : register(c0); float4 lim : register(c2);\n"
    "float4 cr(float x){ float x2=x*x, x3=x2*x;\n"                      /* pesos Catmull-Rom para t=x */
    "  return float4(-0.5*x3+x2-0.5*x, 1.5*x3-2.5*x2+1.0, -1.5*x3+2.0*x2+0.5*x, 0.5*x3-0.5*x2); }\n"
    "float4 main(float2 uv : TEXCOORD0) : COLOR {\n"
    "  float2 p = uv*ts.zw - 0.5; float2 i = floor(p); float2 f = p - i;\n"
    "  float4 wx = cr(f.x), wy = cr(f.y); float3 c = 0;\n"
    "  for (int y=0;y<4;y++){ float3 row=0;\n"
    "    for (int x=0;x<4;x++) row += tex2Dlod(s0, float4((clamp(i+float2(x-1,y-1),lim.xy,lim.zw)+0.5)*ts.xy,0,0)).rgb * wx[x];\n"
    "    c += row*wy[y]; }\n"
    "  return float4(saturate(c),1); }\n";
static const char CAS_HLSL[] =   /* nitidez adaptativa (estilo AMD CAS) sobre a imagem já ampliada */
    "sampler s0 : register(s0); float4 ts : register(c0); float4 sh : register(c1);\n"
    "float3 T(float2 uv){ return tex2Dlod(s0, float4(uv,0,0)).rgb; }\n"
    "float4 main(float2 uv : TEXCOORD0) : COLOR {\n"
    "  float3 b=T(uv+float2(0,-ts.y)), d=T(uv+float2(-ts.x,0)), e=T(uv), f=T(uv+float2(ts.x,0)), h=T(uv+float2(0,ts.y));\n"
    "  float3 mn=min(min(min(d,e),min(f,b)),h), mx=max(max(max(d,e),max(f,b)),h);\n"
    "  float3 amp=sqrt(saturate(min(mn,2.0-mx)/max(mx,1e-4)));\n"
    "  float3 w=amp*lerp(-0.125,-0.2,sh.x);\n"
    "  return float4(saturate(((b+d+f+h)*w+e)/(1.0+4.0*w)),1); }\n";
static IDirect3DPixelShader9 *compile_ps(PD3DCOMPILE comp, const char *src, int len, const char *nm) {
    D3DBLOBX *code = 0, *err = 0; IDirect3DPixelShader9 *ps = 0;
    if (FAILED(comp(src, len, nm, 0, 0, "main", "ps_3_0", 0, 0, &code, &err)) || !code) {
        lg("shader %s não compilou: %s", nm, err ? (char *)err->v->Ptr(err) : "?"); if (err) err->v->Release(err); return 0; }
    if (FAILED(IDirect3DDevice9_CreatePixelShader(g_dev, (const DWORD *)code->v->Ptr(code), &ps))) ps = 0;
    code->v->Release(code); return ps;
}
static void init_upscaler(void) {   /* compila os shaders (sobrevivem ao Reset) */
    HMODULE h = LoadLibraryA("d3dcompiler_47.dll"); PD3DCOMPILE comp;
    if (!h) h = LoadLibraryA("d3dcompiler_43.dll");
    if (!h) { lg("d3dcompiler indisponível: fundos com filtro simples"); return; }
    comp = (PD3DCOMPILE)GetProcAddress(h, "D3DCompile");
    if (!comp) return;
    g_upps = compile_ps(comp, UPSCALE_HLSL, sizeof UPSCALE_HLSL - 1, "upscale");
    if (g_upps && ini_sharpen > 0) g_casps = compile_ps(comp, CAS_HLSL, sizeof CAS_HLSL - 1, "cas");
}
void API APIDLLGetDisplayContext(HDC *dc) {
    *dc = 0;
    if (g_bb) { if (g_framelocked && !g_hudmode) { IDirect3DSurface9_UnlockRect(g_bb); g_lockpending = 1; g_framelocked = 0; }
                if (FAILED(IDirect3DSurface9_GetDC(g_bb, dc))) *dc = 0; }
}
void API APIDLLReleaseDisplayContext(HDC dc) {
    if (g_bb) { IDirect3DSurface9_ReleaseDC(g_bb, dc);
                if (g_lockpending) { lock_rows(g_bb, H); g_framelocked = 1; g_lockpending = 0; } }
}

/* paleta -> formato de pixel da tela (X8R8G8B8) e valores escritos nas variáveis do jogo */
int API APIDLLsetColorTable16(u8 *rgb, u16 *out) {
    int i;
    g_coltab_rgb = rgb; g_coltab16 = out;
    *CFG(0) = 16; *CFG(1) = 1; *CFG(2) = 0;
    *CFG(3) = 8;  *CFG(4) = 1; *CFG(5) = 0;
    *CFG(6) = 0;  *CFG(7) = 1; *CFG(8) = 0;
    for (i = 0; i < 256; i++) out[i] = (u16)(rgb[i*3] << 16 | rgb[i*3+1] << 8 | rgb[i*3+2]);
    return 1;
}

/* ---------- dispositivo ---------- */
static void initial_states(void);
/* recursos em D3DPOOL_DEFAULT (+ state block): precisam sair antes do Reset e voltar depois */
static void release_default_res(void) {
    if (g_framelocked && g_bb) { IDirect3DSurface9_UnlockRect(g_bb); }
    if (g_hold) { IDirect3DSurface9_Release(g_hold); g_hold = 0; }
    if (g_holdtex) { IDirect3DTexture9_Release(g_holdtex); g_holdtex = 0; }
    if (g_rttex) { IDirect3DTexture9_Release(g_rttex); g_rttex = 0; }
    if (g_sb) { IDirect3DStateBlock9_Release(g_sb); g_sb = 0; }
    if (g_hudsb) { IDirect3DStateBlock9_Release(g_hudsb); g_hudsb = 0; }
    if (g_z) { IDirect3DSurface9_Release(g_z); g_z = 0; }
    {   int i; for (i = 0; i < 8; i++) { if (g_mz[i]) { IDirect3DSurface9_Release(g_mz[i]); g_mz[i] = 0; } g_mzvalid[i] = 0; } }
    if (g_bb) { IDirect3DSurface9_Release(g_bb); g_bb = 0; }
    g_inscene = 0; g_boundtex = 0;
}
static void create_default_res(void) {
    HRESULT hr;
    IDirect3DDevice9_GetBackBuffer(g_dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &g_bb);
    g_zgpu = 0;
    if (ini_zgpu && ini_masterZ > 0 &&
        SUCCEEDED(IDirect3DDevice9_CreateDepthStencilSurface(g_dev, W, H, D3DFMT_D24X8, D3DMULTISAMPLE_NONE, 0, FALSE, &g_z, 0))) {
        int i, ok = 1;
        for (i = 0; i < ini_masterZ && ok; i++)
            ok = SUCCEEDED(IDirect3DDevice9_CreateDepthStencilSurface(g_dev, W, H, D3DFMT_D24X8, D3DMULTISAMPLE_NONE, 0, FALSE, &g_mz[i], 0));
        IDirect3DDevice9_SetDepthStencilSurface(g_dev, g_z);
        if (ok) ok = SUCCEEDED(IDirect3DDevice9_StretchRect(g_dev, g_z, 0, g_mz[0], 0, D3DTEXF_NONE));   /* o driver aceita cópia de profundidade? */
        if (ok) g_zgpu = 1;
        else {
            lg("cópia de Z na GPU indisponível: master Z pela CPU");
            for (i = 0; i < 8; i++) if (g_mz[i]) { IDirect3DSurface9_Release(g_mz[i]); g_mz[i] = 0; }
            IDirect3DDevice9_SetDepthStencilSurface(g_dev, 0); IDirect3DSurface9_Release(g_z); g_z = 0;
        }
    }
    if (!g_z) {
        hr = IDirect3DDevice9_CreateDepthStencilSurface(g_dev, W, H, D3DFMT_D16_LOCKABLE, D3DMULTISAMPLE_NONE, 0, FALSE, &g_z, 0);
        if (FAILED(hr)) { lg("D16_LOCKABLE indisponível (%08x), usando D16", hr);
            IDirect3DDevice9_CreateDepthStencilSurface(g_dev, W, H, D3DFMT_D16, D3DMULTISAMPLE_NONE, 0, FALSE, &g_z, 0); }
        IDirect3DDevice9_SetDepthStencilSurface(g_dev, g_z);
    }
    if (ini_hold && g_upps && SUCCEEDED(IDirect3DDevice9_CreateStateBlock(g_dev, D3DSBT_ALL, &g_sb)) &&
        SUCCEEDED(IDirect3DDevice9_CreateTexture(g_dev, 640, 480, 1, D3DUSAGE_DYNAMIC, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &g_holdtex, 0))) {
        D3DLOCKED_RECT lr; int y;
        if (SUCCEEDED(IDirect3DTexture9_LockRect(g_holdtex, 0, &lr, 0, D3DLOCK_DISCARD))) { for (y = 0; y < 480; y++) memset((u8 *)lr.pBits + y * lr.Pitch, 0, 640 * 4); IDirect3DTexture9_UnlockRect(g_holdtex, 0); }
        if (g_casps && FAILED(IDirect3DDevice9_CreateTexture(g_dev, W, H, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &g_rttex, 0))) g_rttex = 0;
    } else if (ini_hold) {
        if (g_sb) { IDirect3DStateBlock9_Release(g_sb); g_sb = 0; }
        if (FAILED(IDirect3DDevice9_CreateOffscreenPlainSurface(g_dev, 640, 480, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &g_hold, 0))) lg("hold buffer falhou");
        else IDirect3DDevice9_ColorFill(g_dev, g_hold, 0, 0);
    }
    if (g_hudtex && FAILED(IDirect3DDevice9_CreateStateBlock(g_dev, D3DSBT_ALL, &g_hudsb))) g_hudsb = 0;
    initial_states();
    IDirect3DDevice9_Clear(g_dev, 0, 0, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
    if (g_framelocked && !g_hudmode) lock_rows(g_bb, H);   /* o jogo estava com a tela travada: devolve ponteiros válidos */
}
static int device_reset(void) {
    HRESULT hr;
    release_default_res();
    hr = IDirect3DDevice9_Reset(g_dev, &g_pp);
    if (FAILED(hr)) { lg("Reset falhou: %08x", hr); return 0; }
    create_default_res();
    lg("dispositivo restaurado (Reset ok)");
    return 1;
}
/* chamado no começo de cada quadro/lock enquanto o dispositivo estiver perdido */
static int try_restore(void) {
    HRESULT hr;
    if (!g_lost || !g_dev) return !g_lost;
    hr = IDirect3DDevice9_TestCooperativeLevel(g_dev);
    if (hr == D3DERR_DEVICELOST) return 0;                  /* ainda perdido: espera */
    if (hr == D3DERR_DEVICENOTRESET && !device_reset()) return 0;
    g_lost = 0; return 1;
}
static void set_lost(const char *onde) { if (!g_lost) { g_lost = 1; lg("dispositivo perdido (%s)", onde); } }
static void release_device(void) {
    if (g_hudtex) { IDirect3DTexture9_Release(g_hudtex); g_hudtex = 0; }
    int i;
    tex_release_all();
    for (i = 0; i < 8; i++) { xfree(g_masterz[i]); g_masterz[i] = 0; }
    release_default_res();
    if (g_upps) { IDirect3DPixelShader9_Release(g_upps); g_upps = 0; }
    if (g_casps) { IDirect3DPixelShader9_Release(g_casps); g_casps = 0; }
    if (g_dev) { IDirect3DDevice9_Release(g_dev); g_dev = 0; }
    g_inscene = g_framelocked = g_lost = 0;
}
static void initial_states(void) {
    int i;
    for (i = 0; i < 256; i++) g_rsid[i] = g_rsval[i] = 0;
    g_flags_prev = 0; g_forceflags = 1; g_bilinear_prev = g_additive_prev = g_mipfilt_prev = g_zfar_prev = -1;
    IDirect3DDevice9_SetFVF(g_dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
    IDirect3DDevice9_SetRenderState(g_dev, D3DRS_LIGHTING, FALSE);
    IDirect3DDevice9_SetRenderState(g_dev, D3DRS_CLIPPING, TRUE);
    IDirect3DDevice9_SetRenderState(g_dev, D3DRS_FOGVERTEXMODE, D3DFOG_NONE);
    IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    IDirect3DDevice9_SetTextureStageState(g_dev, 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    IDirect3DDevice9_SetTextureStageState(g_dev, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetTextureStageState(g_dev, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    /* mesmos estados iniciais do tridx7 (0x100035b0) */
    rs(3, 3); rs(7, 0); rs(8, 3); rs(9, 2); rs(14, 0); rs(15, 0); rs(16, 0);
    tss(16, *CFG(24) ? 2 : 1); tss(17, *CFG(24) ? 2 : 1);
    rs(19, 2); rs(20, 6); rs(21, 2); rs(22, 1); rs(26, *CFG(21)); rs(27, 0); rs(28, 0);
    rs(34, (u32)g_fogr << 16 | (u32)g_fogg << 8 | (u32)g_fogb); rs(35, 0); rs(29, 1);
    rs(23, 8); rs(24, 0); rs(25, 5);
    tss(1, 1);
}
int API APIDLLsetVideoMode(int *rowtable) {
    D3DPRESENT_PARAMETERS pp; HRESULT hr; int i;
    char ini[] = ".\\system\\render.ini";
    if (!g_d3d) return 0;
    ini_masterZ = GetPrivateProfileIntA("Graphics", "masterZBufferCount", 0, ini);
    if (ini_masterZ > 8) ini_masterZ = 8;
    ini_hold = (H > 480) ? GetPrivateProfileIntA("Graphics", "useHoldBuffer", 0, ini) : 0;
    ini_premul = GetPrivateProfileIntA("Graphics", "premultiplyColorAndAlpha", 0, ini);
    ini_direct = GetPrivateProfileIntA("Graphics", "directTextureFlag", 0, ini);
    ini_automip = GetPrivateProfileIntA("Graphics", "allowAutoMipMapping", 0, ini);
    ini_upscale = GetPrivateProfileIntA("Graphics", "d3d9Upscale", 1, ini);
    ini_aniso = GetPrivateProfileIntA("Graphics", "d3d9Aniso", 16, ini);
    ini_vsync = GetPrivateProfileIntA("Graphics", "d3d9VSync", 1, ini);
    ini_sharpen = GetPrivateProfileIntA("Graphics", "d3d9Sharpen", 50, ini);
    ini_trim = GetPrivateProfileIntA("Graphics", "d3d9TrimEdges", 1, ini);
    ini_debugreset = GetPrivateProfileIntA("Graphics", "d3d9DebugReset", 0, ini);
    dbg_nozrestore = GetPrivateProfileIntA("Graphics", "d3d9DebugNoZRestore", 0, ini);
    dbg_nolockframe = GetPrivateProfileIntA("Graphics", "d3d9DebugNoLockFrame", 0, ini);
    ini_hudoverlay = GetPrivateProfileIntA("Graphics", "d3d9HudOverlay", 1, ini);
    ini_zgpu = GetPrivateProfileIntA("Graphics", "d3d9ZGpu", 1, ini);
    release_device();
    xfree(g_rows_saved);
    g_rows = rowtable; g_rows_saved = xalloc(H * 4);
    for (i = 0; i < H; i++) g_rows_saved[i] = rowtable[i];
    memset(&pp, 0, sizeof pp);
    pp.BackBufferWidth = W; pp.BackBufferHeight = H; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.BackBufferCount = 1;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow = g_hwnd;
    pp.Windowed = GetPrivateProfileIntA("Graphics", "d3d9Windowed", 0, ini);
    pp.Flags = D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
    pp.FullScreen_RefreshRateInHz = 0; pp.PresentationInterval = ini_vsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
    hr = IDirect3D9_CreateDevice(g_d3d, g_card, D3DDEVTYPE_HAL, g_hwnd,
        D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &pp, &g_dev);
    if (FAILED(hr)) hr = IDirect3D9_CreateDevice(g_d3d, g_card, D3DDEVTYPE_HAL, g_hwnd,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &pp, &g_dev);
    if (FAILED(hr)) { lg("CreateDevice %dx%d falhou: %08x", W, H, hr); return 0; }
    g_pp = pp; g_lost = 0;
    xfree(g_dummy); g_dummy = xalloc(W * H * 4 + 64);
    xfree(g_hud); g_hud = 0;
    if (ini_hudoverlay && SUCCEEDED(IDirect3DDevice9_CreateTexture(g_dev, W, H, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_hudtex, 0))) {
        g_hud = xalloc(W * H * 4); for (i = 0; i < W * H; i++) g_hud[i] = HUDKEY;
    } else g_hudtex = 0;
    for (i = 0; i < ini_masterZ; i++) g_masterz[i] = xalloc(W * H * 2);
    {   D3DCAPS9 caps; g_maxaniso = 1;
        if (ini_aniso > 1 && SUCCEEDED(IDirect3DDevice9_GetDeviceCaps(g_dev, &caps)) && (caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC))
            g_maxaniso = ini_aniso < (int)caps.MaxAnisotropy ? ini_aniso : (int)caps.MaxAnisotropy;
    }
    if (ini_hold && ini_upscale) init_upscaler();
    create_default_res();
    if (g_holdtex) lg("fundos: upscaling bicúbico (Catmull-Rom)%s ativo", g_rttex ? " + nitidez CAS" : "");
    SetCursorPos(W - 1, H - 1);
    while (ShowCursor(FALSE) >= 0) ;
    for (i = 0; i < 3; i++) { APIDLLclear(); APIDLLtoggle(); }
    lg("setVideoMode %dx%dx%d ok (hold=%d masterZ=%d aniso=%d vsync=%d upscale=%d zgpu=%d hud=%d)", W, H, BPP, ini_hold, ini_masterZ, g_maxaniso, ini_vsync, g_holdtex != 0, g_zgpu, g_hudtex != 0);
    return 1;
}
int API APIDLLsetVideoMode2(int w, int h, int bpp, int *rowtable) { lg("setVideoMode2(%d,%d,%d,%08x)", w, h, bpp, (u32)rowtable); W = w; H = h; BPP = bpp; return APIDLLsetVideoMode(rowtable); }
int API APIDLLrestoreVideoMode(void) {
    if (g_framelocked) APIDLLunlockFrame();
    release_device();
    while (ShowCursor(TRUE) < 1) ;
    lg("restoreVideoMode");
    return 1;
}
int API APIDLLkill(void) { release_device(); if (g_d3d) { IDirect3D9_Release(g_d3d); g_d3d = 0; } return 1; }
int API APIDLLinit(HWND hwnd, u32 *cfg) {
    int i;
    APIDLLkill();
    g_hwnd = hwnd;
    if (cfg && cfg != g_cfg) for (i = 0; i < 35; i++) g_cfg[i] = cfg[i];
    g_d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!g_vstamp) { g_vstamp = xalloc(MAXGAMEV * 4); g_vmap = xalloc(MAXGAMEV * 4); }
    lg("init hwnd=%08x d3d9=%08x", (u32)hwnd, (u32)g_d3d);
    return g_d3d != 0;
}
int API APIDLLselectCard(int card) { g_card = card; return APIDLLinit(g_hwnd, g_cfg); }
int API APIDLLbuildCardList(int *count, char **names, char **descs, u32 *vendor, u32 *device) {
    static char nm[512], ds[512]; D3DADAPTER_IDENTIFIER9 id;
    *count = 1; xstrcpy(nm, "Direct3D 9", 512); xstrcpy(ds, "Direct3D 9 (tridx9)", 512);
    vendor[0] = device[0] = 0;
    if (g_d3d && SUCCEEDED(IDirect3D9_GetAdapterIdentifier(g_d3d, 0, 0, &id))) {
        xstrcpy(ds, id.Description, 512); vendor[0] = id.VendorId; device[0] = id.DeviceId; }
    names[0] = nm; descs[0] = ds;
    return 1;
}
int API APIDLLgetVideoMemory(u32 *total, u32 *freem, u32 *x) {
    if (!total || !freem || !x) return 0;
    *x = 0; *total = *freem = g_dev ? IDirect3DDevice9_GetAvailableTextureMem(g_dev) : 256u << 20;
    return 1;
}
void API APIDLLInformation(HINSTANCE h, u8 *out) {
    lg("Information(%08x, %08x)", (u32)h, (u32)out);
    memset(out, 0, 0x772 * 4);
    xstrcpy((char *)out, "Direct3D 9 (NocturneFix tridx9)", 256);
    xstrcpy((char *)out + 0x100, "Terminal Reality Inc.", 256);
    /* handshake conferido pelo jogo (0x531e80): versão 1.00, tipo 1, flags bit0, 0x10 */
#ifdef BW   /* handshake do tridx7 do BW (0x10001970): 0x100, 0x100, 0xffff, flags 3, 0x10 */
    *(u16 *)(out + 0x200) = 0x100; *(u16 *)(out + 0x202) = 0x100; *(u16 *)(out + 0x204) = 0xffff;
    *(u32 *)(out + 0x208) = 3;     *(u32 *)(out + 0x20c) = 0x10;
#else
    *(u16 *)(out + 0x200) = 0x100; *(u16 *)(out + 0x204) = 1;
    *(u32 *)(out + 0x208) = 1;     *(u32 *)(out + 0x20c) = 0x10;
#endif
    (void)h;
}
/* partículas e linhas: vazios no tridx7 original */
int API APIDLLaddParticle(void) { return 0; }
int API APIDLLflushParticleList(void) { return 0; }
int API APIDLLadd3dLine(void) { return 0; }
int API APIDLLflushLineList(void) { return 0; }

#ifdef BW
/* ======================= funções extras do tridx7 do Blair Witch ======================= */
static int fround(float f) { return (int)(f < 0 ? f - 0.5f : f + 0.5f); }

/* drawPolyList3: triângulos indexados (u16 x3) sobre vértices do jogo com u/v próprios (porte de 0x10005450/0x10005550) */
static u16 pl3_vert(int gi, u8 *base, u32 f) {
    if ((u32)gi >= MAXGAMEV) gi = 0;
    if (g_vstamp[gi] != g_polylist_stamp) {
        g_vstamp[gi] = g_polylist_stamp; g_vmap[gi] = g_nv;
        if (g_nv >= MAXV) return 0;
        conv((GV *)(base + gi * 0x30), &g_v[g_nv++], f, 0x100);
    }
    return (u16)g_vmap[gi];
}
int API APIDLLdrawPolyList3(u8 *verts, u16 *tris, int n, u32 f) {
    int i;
    if (!g_inscene) return 0;
    if (g_srcalpha && (f & 1)) f |= 0x22;
    flush(); set_flags(f); g_polylist_stamp++;
    for (i = 0; i < n; i++, tris += 3) {
        if (g_ni + 3 > MAXV * 3 || g_nv + 3 > MAXV) { flush(); g_polylist_stamp++; }
        g_idx[g_ni++] = pl3_vert(tris[0], verts, f);
        g_idx[g_ni++] = pl3_vert(tris[1], verts, f);
        g_idx[g_ni++] = pl3_vert(tris[2], verts, f);
    }
    flush();
    return 1;
}

/* culling usado pelo polyListTL/lineListD3DTL: 0 -> CCW, senão CW (como o original) */
int API APIDLLenableCulling(int on) { g_cull = on ? 2 : 3; return 1; }

/* polyListTL: vértices do jogo em float (64 bytes) já transformados (porte de 0x10005da0) */
static TLV *g_tlbuf; static int g_tlcap;
static u32 colf(float r, float g, float b, float a) {
    if (ini_premul && *CFG(9) == 1) { r *= a; g *= a; b *= a; a = 1.0f; }
    return (u32)fround(255.0f * a) << 24 | ((u32)fround(255.0f * r) & 0xff) << 16 | ((u32)fround(255.0f * g) & 0xff) << 8 | ((u32)fround(255.0f * b) & 0xff);
}
int API APIDLLpolyListTL(u8 *src, int nv, u16 *idx, int ntri, u32 f) {
    int i;
    if (!g_dev || !g_inscene || nv <= 0 || ntri <= 0) return 1;
    flush(); set_flags(f); rs(22, g_cull);
    if (nv > g_tlcap) { xfree(g_tlbuf); g_tlcap = nv + 1024; g_tlbuf = xalloc(g_tlcap * sizeof(TLV)); if (!g_tlbuf) { g_tlcap = 0; return 0; } }
    for (i = 0; i < nv; i++, src += 0x40) {
        const float *p = (const float *)src; TLV *o = &g_tlbuf[i];
        o->x = p[5]; o->y = p[6]; o->rhw = p[3];
        o->z = 1.0f - p[3]; if (o->z < 0.0f) o->z = 0.0f;
        o->color = colf(p[11], p[10], p[9], p[12]);
        o->spec = (u32)fround(255.0f * (1.0f - p[13])) << 24;
        o->u = p[7]; o->v = p[8];
    }
    IDirect3DDevice9_DrawIndexedPrimitiveUP(g_dev, D3DPT_TRIANGLELIST, 0, nv, ntri, idx, D3DFMT_INDEX16, g_tlbuf, sizeof(TLV));
    return 1;
}
/* lineListD3DTL: linhas com D3DTLVERTEX (mesmo layout do TLV) */
int API APIDLLlineListD3DTL(TLV *v, int n, u32 f) {
    if (!g_dev || !g_inscene || n < 2) return 1;
    if (n > 16000) n = 16000;
    flush(); set_flags(f); rs(22, g_cull);
    IDirect3DDevice9_DrawPrimitiveUP(g_dev, D3DPT_LINELIST, n / 2, v, sizeof(TLV));
    return 1;
}

/* capacidade do cache de texturas por tamanho (render.ini [Textures] maxTexturesN) */
int API APIDLLgetTextureInfo(int size) {
    char k[32] = "maxTextures"; char d[12]; int i = 0, j = 11, v = size > 0 ? size : 0;
    do { d[i++] = (char)('0' + v % 10); v /= 10; } while (v && i < 11);
    while (i) k[j++] = d[--i]; k[j] = 0;
    return GetPrivateProfileIntA("Textures", k, 0, ".\\system\\render.ini");
}

/* textura BGRA de 32 bits (personagens etc.) */
int API APIDLLselectTextureBGRA(u8 *obj, int size, u32 *bgra) {
    TEX *t; g_srcpix = g_srcpal = g_srcalpha = 0; g_srcbgra = bgra; g_texsize = size;
    if (!g_dev) return 0;
    t = tex_get(obj, size, 0); g_curtex = t ? t->t : 0; return 1;
}
int API APIDLLupdateTextureBGRA(u8 *obj, int size, u32 *bgra) {
    TEX *t; g_srcpix = g_srcpal = g_srcalpha = 0; g_srcbgra = bgra; g_texsize = size;
    if (!g_dev) return 0;
    flush(); t = tex_get(obj, size, 1); g_curtex = t ? t->t : 0; return 1;
}

/* lockTexture/unlockTexture: o jogo escreve direto na textura (A8R8G8B8) pela tabela de linhas */
static IDirect3DTexture9 *g_locktex; static int g_locksize;
int API APIDLLlockTexture(u8 *obj) {
    TEX *t; D3DLOCKED_RECT lr; int i, n;
    if (!g_dev) return 0;
    flush(); g_srcpix = g_srcpal = g_srcalpha = 0; g_srcbgra = 0;
    t = tex_get(obj, 0, 0); if (!t || !t->t) return 0;
    if (FAILED(IDirect3DTexture9_LockRect(t->t, 0, &lr, 0, 0))) return 0;
    g_locktex = t->t; g_locksize = t->size; n = t->size < H ? t->size : H;
    for (i = 0; i < n; i++) g_rows[i] = (int)((u8 *)lr.pBits + i * lr.Pitch);
    lg("lockTexture %s %d", (char *)(obj + 8), t->size);
    return 1;
}
int API APIDLLunlockTexture(void) {
    D3DLOCKED_RECT lr; int i, y;
    if (!g_locktex) return 0;
    for (i = 0; i < H; i++) g_rows[i] = g_rows_saved[i];
    IDirect3DTexture9_UnlockRect(g_locktex, 0);
    if (IDirect3DTexture9_GetLevelCount(g_locktex) > 1 && SUCCEEDED(IDirect3DTexture9_LockRect(g_locktex, 0, &lr, 0, D3DLOCK_READONLY))) {
        for (y = 0; y < g_locksize; y++) memcpy(g_texbuf + y * g_locksize, (u8 *)lr.pBits + y * lr.Pitch, g_locksize * 4);
        IDirect3DTexture9_UnlockRect(g_locktex, 0);
        tex_levels(g_locktex, g_locksize);   /* refaz os mipmaps a partir do nível 0 */
    }
    g_locktex = 0; return 1;
}

/* névoa: cor em float 0..1, início/fim repassados crus (como o original) */
int API APIDLLsetFog(float r, float g, float b, u32 start, u32 end) {
    int R = fround(r * 255.0f), G = fround(g * 255.0f), B = fround(b * 255.0f);
    if (R > 255) R = 255; if (R < 0) R = 0; if (G > 255) G = 255; if (G < 0) G = 0; if (B > 255) B = 255; if (B < 0) B = 0;
    g_fogr = R; g_fogg = G; g_fogb = B;
    if (g_dev) {
        flush(); g_rsid[34] = 0; rs(34, (u32)R << 16 | (u32)G << 8 | (u32)B);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_FOGSTART, start);
        IDirect3DDevice9_SetRenderState(g_dev, D3DRS_FOGEND, end);
    }
    return 1;
}
/* textura repetida (0) ou presa na borda (1) em U e V */
int API APIDLLsetTextureClamp(int u, int v) {
    if (!g_dev) return 1;
    flush();
    IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_ADDRESSU, u ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
    IDirect3DDevice9_SetSamplerState(g_dev, 0, D3DSAMP_ADDRESSV, v ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
    g_rsid[3] = 0;   /* invalida o cache de TEXTUREADDRESS */
    return 1;
}

/* modo "X": tela 2D pura (vídeos/telas estáticas). O jogo escreve num buffer na RAM (w x h x bpp);
   toggleX converte para X8R8G8B8 numa superfície e apresenta esticado na tela inteira. */
static u8 *g_xbuf; static int g_xw, g_xh, g_xbpp, g_xpitch, g_xlocked; static IDirect3DSurface9 *g_xsurf;
static void x_release(void) { if (g_xsurf) { IDirect3DSurface9_Release(g_xsurf); g_xsurf = 0; } }
int API APIDLLsetVideoModeX(int w, int h, int bpp, int card) {
    D3DPRESENT_PARAMETERS pp; HRESULT hr; char ini[] = ".\\system\\render.ini";
    lg("setVideoModeX(%d,%d,%d,%d)", w, h, bpp, card);
    if (!g_d3d || w <= 0 || h <= 0) return 0;
    x_release(); release_device();
    g_xw = w; g_xh = h; g_xbpp = bpp == 16 ? 16 : 32; g_xpitch = w * g_xbpp / 8;
    xfree(g_xbuf); g_xbuf = xalloc(g_xpitch * h + 64);
    memset(&pp, 0, sizeof pp);
    pp.BackBufferWidth = w; pp.BackBufferHeight = h; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.BackBufferCount = 1;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow = g_hwnd;
    pp.Windowed = GetPrivateProfileIntA("Graphics", "d3d9Windowed", 0, ini);
    pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    hr = IDirect3D9_CreateDevice(g_d3d, card >= 0 ? card : 0, D3DDEVTYPE_HAL, g_hwnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &pp, &g_dev);
    if (FAILED(hr)) hr = IDirect3D9_CreateDevice(g_d3d, 0, D3DDEVTYPE_HAL, g_hwnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &pp, &g_dev);
    if (FAILED(hr)) { lg("setVideoModeX: CreateDevice falhou %08x", hr); return 0; }
    g_pp = pp;
    if (FAILED(IDirect3DDevice9_CreateOffscreenPlainSurface(g_dev, w, h, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &g_xsurf, 0))) g_xsurf = 0;
    IDirect3DDevice9_GetBackBuffer(g_dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &g_bb);
    IDirect3DDevice9_Clear(g_dev, 0, 0, D3DCLEAR_TARGET, 0, 1.0f, 0); IDirect3DDevice9_Present(g_dev, 0, 0, 0, 0);
    return 1;
}
int API APIDLLlockFrameX(void) {
    int i;
    if (!g_xbuf || !g_rows) return 0;
    for (i = 0; i < g_xh; i++) g_rows[i] = (int)(g_xbuf + i * g_xpitch);
    g_xlocked = 1; return 1;
}
int API APIDLLunlockFrameX(void) {
    int i;
    if (!g_xlocked) return 0;
    for (i = 0; i < g_xh; i++) g_rows[i] = g_rows_saved[i];
    g_xlocked = 0; return 1;
}
int API APIDLLtoggleX(void) {
    D3DLOCKED_RECT lr; int x, y;
    if (!g_dev || !g_xsurf || !g_xbuf) return 1;
    if (SUCCEEDED(IDirect3DSurface9_LockRect(g_xsurf, &lr, 0, 0))) {
        for (y = 0; y < g_xh; y++) {
            u32 *d = (u32 *)((u8 *)lr.pBits + y * lr.Pitch);
            if (g_xbpp == 32) memcpy(d, g_xbuf + y * g_xpitch, g_xw * 4);
            else { const u16 *sp = (const u16 *)(g_xbuf + y * g_xpitch);   /* RGB565 */
                for (x = 0; x < g_xw; x++) { u32 c = sp[x], r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
                    d[x] = (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2); } }
        }
        IDirect3DSurface9_UnlockRect(g_xsurf);
    }
    if (g_bb) IDirect3DDevice9_StretchRect(g_dev, g_xsurf, 0, g_bb, 0, D3DTEXF_LINEAR);
    IDirect3DDevice9_Present(g_dev, 0, 0, 0, 0);
    return 1;
}
int API APIDLLrestoreVideoModeX(void) {
    lg("restoreVideoModeX");
    x_release(); release_device();
    xfree(g_xbuf); g_xbuf = 0; g_xlocked = 0;
    return 1;
}
#endif

BOOL WINAPI DllMainCRTStartup(HINSTANCE h, DWORD r, void *x) { if (r == DLL_PROCESS_ATTACH) { g_self = h; lg("tridx9 carregado"); } return TRUE; }
