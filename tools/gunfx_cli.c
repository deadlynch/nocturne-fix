/* Teste no Linux do src/fix/gunfx.h (o mesmo código que vai no NocturneFix.exe).
 *   cc -O2 -o gunfx tools/gunfx_cli.c
 *   ./gunfx wav <cat 1-5> entrada.wav saida.wav     processa um WAV (1 arma, 2 leve, 3 loop, 4 corpo, 5 mecânica)
 *   ./gunfx pod ARQUIVO.POD                        aplica no .POD (desfazer: ARQUIVO.POD.nfsom)
 *   ./gunfx restore ARQUIVO.POD                    desfaz
 *   REVERB=tools/reverb_noc.txt JOGO=N ./gunfx pod X.POD   também aplica os presets de reverb nos .SET
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
typedef unsigned char u8; typedef unsigned int u32;
static int meq(const u8 *a, const u8 *b, unsigned n) { return memcmp(a, b, n) == 0; }
static void *gfx_alloc(u32 n) { return calloc(1, n); }
static void gfx_free(void *p) { free(p); }
static int gfx_rd(void *h, u32 off, void *b, u32 n) { return fseek(h, off, SEEK_SET) == 0 && fread(b, 1, n, h) == n; }
static int gfx_wr(void *h, u32 off, const void *b, u32 n) { return fseek(h, off, SEEK_SET) == 0 && fwrite(b, 1, n, h) == n && fflush(h) == 0; }
static u32 gfx_size(void *h) { fseek(h, 0, SEEK_END); return (u32)ftell(h); }
static int gfx_trunc(void *h, u32 n) { fflush(h); return ftruncate(fileno(h), n) == 0; }
static u8 *gfx_readfile(const char *p, u32 *n) {
    FILE *f = fopen(p, "rb"); u8 *b; if (!f) return 0;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET); b = malloc(*n + 1);
    if (fread(b, 1, *n, f) != *n) { free(b); b = 0; } fclose(f); return b;
}
static int gfx_writefile(const char *p, const void *b, u32 n) { FILE *f = fopen(p, "wb"); int ok; if (!f) return 0; ok = fwrite(b, 1, n, f) == n; return fclose(f) == 0 && ok; }
static void gfx_delete(const char *p) { unlink(p); }
#include "../src/fix/gunfx.h"

int main(int c, char **v) {
    clock_t t0 = clock();
    if (c == 5 && !strcmp(v[1], "wav")) {
        u32 n, on; u8 *w = gfx_readfile(v[3], &n), *o; gx_isloop = getenv("LOOP") != 0; gx_amb_st = getenv("AMBST") != 0;
        if (!w || !(o = gx_process(w, n, atoi(v[2]), &on))) { fprintf(stderr, "falhou\n"); return 1; }
        gfx_writefile(v[4], o, on);
    } else if (c == 3 && (!strcmp(v[1], "pod") || !strcmp(v[1], "restore"))) {
        char side[4096]; int falhas, r, cams; u32 rn = 0; char *rt = getenv("REVERB") ? (char *)gfx_readfile(getenv("REVERB"), &rn) : 0; FILE *f = fopen(v[2], "r+b");
        if (!f) { perror(v[2]); return 1; }
        snprintf(side, sizeof side, "%s.nfsom", v[2]);
        if (rt) { gx_rvtab = rt; gx_rvn = rn; gx_jogo = getenv("JOGO") ? getenv("JOGO")[0] : 'N'; }
        gx_forca_mono = getenv("MONO") != 0; gx_amb_st = getenv("AMBST") != 0; gx_falas = getenv("FALAS") != 0;
        r = gx_pod(f, side, v[1][0] == 'r', &falhas, &cams);
        fclose(f);
        printf("resultado %d (cenários %d, câmeras %d), falhas %d\n", r, gx_nset, cams, falhas);
        if (r < 0) return 1;
    } else { fprintf(stderr, "uso: gunfx wav <cat> in out | pod ARQ | restore ARQ\n"); return 2; }
    fprintf(stderr, "%.2f s\n", (double)(clock() - t0) / CLOCKS_PER_SEC);
    return 0;
}
