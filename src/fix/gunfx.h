/*
 * gunfx.h - sons de armas remasterizados (estilo "BF") para Nocturne e Blair Witch I-III.
 *
 * Não embute nenhum som: processa os WAVs que já estão no .POD do jogo da pessoa e anexa os
 * resultados no fim do próprio .POD, repontando só as entradas da tabela. Os dados originais
 * continuam no arquivo; o desfazer restaura a tabela e corta o arquivo no tamanho original
 * (arquivo "<pod>.nfsom" guarda as duas tabelas).
 *
 * Cadeia (calibrada contra a versão de referência em ffmpeg, tools/gunfx_ref.sh):
 *   48 kHz (sinc janelado) -> passa-altas 25 Hz -> EQ (-3 dB 220 Hz, +4 dB 3 kHz, +3 dB 6,5 kHz)
 *   -> excitador harmônico (realce do estalo perdido nos 22 kHz) -> saturação tanh -> compressor
 *   -> [armas] impacto grave sintetizado (varredura 120->40 Hz) + cauda de ambiente por convolução
 *      com resposta sintética (reflexões em 0,11/0,24/0,47 s + ruído rosa decaindo ~2,4 s)
 *   -> ganho pelo RMS do original (+3 dB) -> limitador -> mono 16 bits.
 *
 * Sem libm/CRT (o patcher não tem runtime C): matemática própria em double.
 * O includer define antes:
 *   static void *gfx_alloc(u32 n);  (zerado)       static void gfx_free(void *p);
 *   static int gfx_rd(void *h, u32 off, void *b, u32 n);   static int gfx_wr(void *h, u32 off, const void *b, u32 n);
 *   static u32 gfx_size(void *h);   static int gfx_trunc(void *h, u32 n);
 *   static u8 *gfx_readfile(const char *p, u32 *n);  static int gfx_writefile(const char *p, const void *b, u32 n);
 *   static void gfx_delete(const char *p);
 */

/* ---------- matemática ---------- */
#define GX_PI 3.14159265358979323846
#define GX_LN2 0.69314718055994530942
typedef union { double d; u32 w[2]; } gx_dbl;

static double gx_fabs(double x) { return x < 0 ? -x : x; }
static int gx_round(double x) { return (int)(x < 0 ? x - 0.5 : x + 0.5); }
static double gx_floor(double x) { int i = (int)x; return (double)(i - (x < (double)i)); }
static double gx_sqrt(double x) {
    gx_dbl u; double r; int i;
    if (x <= 0) return 0;
    u.d = x; u.w[1] = (u.w[1] >> 1) + 0x1FF80000u; u.w[0] = 0; r = u.d;
    for (i = 0; i < 6; i++) r = 0.5 * (r + x / r);
    return r;
}
static double gx_exp(double x) {
    gx_dbl u; double r, s = 1, t = 1; int k, i;
    if (x < -700) return 0;
    if (x > 700) x = 700;
    k = gx_round(x * 1.44269504088896340736);
    r = x - k * GX_LN2;
    for (i = 1; i <= 16; i++) { t *= r / i; s += t; }
    u.d = s; u.w[1] += (u32)k << 20;
    return u.d;
}
static double gx_log(double x) {
    gx_dbl u; double m, z, z2, s = 0, t; int e, i;
    if (x < 1e-300) return -690.8;
    u.d = x; e = (int)((u.w[1] >> 20) & 0x7ff) - 1023;
    u.w[1] = (u.w[1] & 0x000fffffu) | 0x3ff00000u; m = u.d;
    if (m > 1.41421356237309504880) { m *= 0.5; e++; }
    z = (m - 1) / (m + 1); z2 = z * z; t = z;
    for (i = 1; i < 41; i += 2) { s += t / i; t *= z2; }
    return 2 * s + e * GX_LN2;
}
static double gx_db(double g) { return gx_exp(g * 0.11512925464970228420); }   /* 10^(g/20) */
static double gx_sin(double x) {
    double q = x / (2 * GX_PI), x2, s, t; int i;
    q -= gx_floor(q + 0.5); x = q * 2 * GX_PI;
    if (x > GX_PI / 2) x = GX_PI - x; else if (x < -GX_PI / 2) x = -GX_PI - x;
    x2 = x * x; s = t = x;
    for (i = 1; i < 13; i++) { t *= -x2 / ((2 * i) * (2 * i + 1)); s += t; }
    return s;
}
static double gx_cos(double x) { return gx_sin(x + GX_PI / 2); }
static double gx_tanh(double x) { double e; if (x > 20) return 1; if (x < -20) return -1; e = gx_exp(2 * x); return (e - 1) / (e + 1); }

/* PRNG determinístico (xorshift32) */
static u32 gx_seed;
static double gx_white(void) { gx_seed ^= gx_seed << 13; gx_seed ^= gx_seed >> 17; gx_seed ^= gx_seed << 5; return (double)(int)(gx_seed >> 1) / 1073741823.5 - 1.0; }

/* ---------- biquads (RBJ, como os filtros do ffmpeg) ---------- */
#define SR 48000
static int gx_sr = SR;   /* taxa usada por filtros/compressor/limitador (48 kHz, exceto falas: taxa original) */
typedef struct { double b0, b1, b2, a1, a2, x1, x2, y1, y2; } gx_bq;
static void bq_norm(gx_bq *f, double b0, double b1, double b2, double a0, double a1, double a2) {
    f->b0 = b0 / a0; f->b1 = b1 / a0; f->b2 = b2 / a0; f->a1 = a1 / a0; f->a2 = a2 / a0; f->x1 = f->x2 = f->y1 = f->y2 = 0;
}
static void bq_hp(gx_bq *f, double f0, double q) {
    double w = 2 * GX_PI * f0 / gx_sr, c = gx_cos(w), a = gx_sin(w) / (2 * q);
    bq_norm(f, (1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a);
}
static void bq_lp(gx_bq *f, double f0, double q) {
    double w = 2 * GX_PI * f0 / gx_sr, c = gx_cos(w), a = gx_sin(w) / (2 * q);
    bq_norm(f, (1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a);
}
static void bq_peak(gx_bq *f, double f0, double q, double g) {
    double w = 2 * GX_PI * f0 / gx_sr, c = gx_cos(w), a = gx_sin(w) / (2 * q), A = gx_exp(g * 0.05756462732485114210);
    bq_norm(f, 1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
}
static void bq_lshelf(gx_bq *f, double f0, double q, double g) {
    double w = 2 * GX_PI * f0 / gx_sr, c = gx_cos(w), a = gx_sin(w) / (2 * q), A = gx_exp(g * 0.05756462732485114210), r = 2 * gx_sqrt(A) * a;
    bq_norm(f, A * ((A + 1) - (A - 1) * c + r), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - r),
            (A + 1) + (A - 1) * c + r, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - r);
}
static double bq_run(gx_bq *f, double x) {
    double y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2 - f->a1 * f->y1 - f->a2 * f->y2;
    f->x2 = f->x1; f->x1 = x; f->y2 = f->y1; f->y1 = y; return y;
}
static void bq_buf(gx_bq *f, double *x, int n) { int i; for (i = 0; i < n; i++) x[i] = bq_run(f, x[i]); }

/* ---------- excitador (distorção "tap" do Calf/aexciter do ffmpeg) ---------- */
static double gx_D(double x) { return gx_sqrt(gx_fabs(x)); }
static void gx_exciter(double *x, int n, double amount, double drive, double freq) {
    gx_bq h[4]; int i;
    double rdrive = 12.0 / drive, rbdr = rdrive / 10.5 * 780.0 / 33.0, kpa, kpb, ap, kc, srct, sq, knb, kna, an, imr, pwrq, pm = 0, po = 0;
    kpa = gx_D(2 * rdrive * rdrive - 1) + 1; kpb = (2 - kpa) / 2; ap = (rdrive * rdrive - kpa + 1) / 2;
    kc = kpa / gx_D(2 * gx_D(2 * rdrive * rdrive - 1) - 2 * rdrive * rdrive);
    srct = (0.1 * gx_sr) / (0.1 * gx_sr + 1); sq = kc * kc + 1;
    knb = -rbdr / gx_D(sq); kna = 2 * kc * rbdr / gx_D(sq); an = rbdr * rbdr / sq;
    imr = 2 * knb + gx_D(2 * kna + 4 * an - 1); pwrq = 2 / (imr + 1);
    for (i = 0; i < 4; i++) bq_hp(&h[i], freq, 0.70710678118654752440);
    for (i = 0; i < n; i++) {
        double s = bq_run(&h[1], bq_run(&h[0], x[i])), med;
        if (s >= 0) med = (gx_D(ap + s * (kpa - s)) + kpb) * pwrq;
        else med = -(gx_D(an - s * (kna + s)) + knb) * pwrq;
        s = srct * (med - pm + po); pm = med; po = s;
        s = bq_run(&h[3], bq_run(&h[2], s));
        x[i] += s * amount;
    }
}

/* ---------- compressor (acompressor do ffmpeg: detecção RMS, joelho 2,83) ---------- */
static void gx_comp(double *x, int n, double thr, double ratio, double att_ms, double rel_ms, double makeup) {
    double knee = 2.82843, thres = gx_log(thr), lks = thr / gx_sqrt(knee), lke = thr * gx_sqrt(knee), aks = lks * lks;
    double ks = gx_log(lks), ke = gx_log(lke), cke = (ke - thres) / ratio + thres;
    double ac = 1.0 / (att_ms * gx_sr / 4000.0), rc = 1.0 / (rel_ms * gx_sr / 4000.0), ls = 0; int i;
    if (ac > 1) ac = 1; if (rc > 1) rc = 1;
    for (i = 0; i < n; i++) {
        double a = x[i] * x[i], g = 1;
        ls += (a - ls) * (a > ls ? ac : rc);
        if (ls > 0 && ls > aks) {
            double slope = 0.5 * gx_log(ls), gain = (slope - thres) / ratio + thres;
            if (slope < ke) {   /* interpolação de Hermite no joelho */
                double w = ke - ks, t = (slope - ks) / w, m0 = w, m1 = w / ratio, t2 = t * t;
                gain = (2 * ks + m0 - 2 * cke + m1) * t2 * t + (-3 * ks - 2 * m0 + 3 * cke - m1) * t2 + m0 * t + ks;
            }
            g = gx_exp(gain - slope);
        }
        x[i] *= g * makeup;
    }
}

/* ---------- limitador com antecipação ---------- */
static void gx_limit(double *x, int n, double lim, int la, double rel_ms) {
    double g = 1, rc = 1 - gx_exp(-1.0 / (rel_ms * gx_sr / 1000.0)); int i, j;
    for (i = 0; i < n; i++) {
        double pk = 0, t;
        for (j = i; j < n && j <= i + la; j++) if (gx_fabs(x[j]) > pk) pk = gx_fabs(x[j]);
        t = pk > lim ? lim / pk : 1;
        if (t < g) g = t; else g += (t - g) * rc;
        x[i] *= g;
    }
}
static double gx_rms(const double *x, int n) { double s = 0; int i; for (i = 0; i < n; i++) s += x[i] * x[i]; return n ? gx_sqrt(s / n) : 0; }

/* ---------- reamostragem para 48 kHz: sinc com janela de Kaiser (β 9), 32 lóbulos por lado ---------- */
#define RS_W 32
#define RS_P 512
static double *gx_rtab;
static double gx_i0(double x) { double s = 1, t = 1; int k; for (k = 1; k < 40; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
static double *gx_resample(const double *x, int n, int sr, int *on) {
    double step = (double)sr / SR, *y; int m = (int)((double)n * SR / sr + 0.5), j, i;
    if (!gx_rtab) {
        double fc = 0.485, b = 9.0, ib = 1.0 / gx_i0(b);
        gx_rtab = gfx_alloc((RS_W * RS_P + 2) * sizeof(double));
        if (!gx_rtab) return 0;
        for (i = 0; i <= RS_W * RS_P + 1; i++) {
            double t = (double)i / RS_P, u = t / RS_W, s = t == 0 ? 2 * fc : gx_sin(2 * GX_PI * fc * t) / (GX_PI * t);
            gx_rtab[i] = u >= 1 ? 0 : s * gx_i0(b * gx_sqrt(1 - u * u)) * ib;
        }
    }
    if (!(y = gfx_alloc((u32)(m + 1) * sizeof(double)))) return 0;
    for (j = 0; j < m; j++) {
        double p = j * step, acc = 0; int c = (int)p;
        for (i = c - RS_W + 1; i <= c + RS_W; i++) {
            double t = gx_fabs(p - i) * RS_P; int k = (int)t; double fr = t - k;
            if (i < 0 || i >= n || k >= RS_W * RS_P) continue;
            acc += x[i] * (gx_rtab[k] + (gx_rtab[k + 1] - gx_rtab[k]) * fr);
        }
        y[j] = acc;
    }
    *on = m; return y;
}

/* ---------- FFT radix-2 e convolução com a resposta de ambiente ---------- */
static double *gx_cs, *gx_sn, *gx_hre, *gx_him; static int gx_fn;
static void gx_fft(double *re, double *im, int n, int inv) {
    int i, j = 0, len, step = gx_fn / n;
    for (i = 1; i < n; i++) {
        int bit = n >> 1; double t;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (len = 2; len <= n; len <<= 1) {
        int half = len >> 1, ts = (n / len) * step, k;
        for (i = 0; i < n; i += len)
            for (k = 0; k < half; k++) {
                double wr = gx_cs[k * ts], wi = inv ? gx_sn[k * ts] : -gx_sn[k * ts];
                double *ar = re + i + k, *ai = im + i + k, *br = ar + half, *bi = ai + half;
                double xr = *br * wr - *bi * wi, xi = *br * wi + *bi * wr;
                *br = *ar - xr; *bi = *ai - xi; *ar += xr; *ai += xi;
            }
    }
}
#define IR_LEN (3 * SR)
/* resposta de ambiente: reflexões + ruído rosa (Kellet, como o anoisesrc) decaindo, abafado; normalizada pela norma L1 (afir irnorm=1) */
static double *gx_make_ir(void) {
    double *h = gfx_alloc(IR_LEN * sizeof(double)), b[7] = {0}, s = 0; gx_bq l1, l2, hp; int i;
    if (!h) return 0;
    gx_seed = 0x4E465831u;
    for (i = 0; i < IR_LEN; i++) {
        double w = gx_white(), t = (double)i / SR, pk;
        b[0] = 0.99886 * b[0] + w * 0.0555179; b[1] = 0.99332 * b[1] + w * 0.0750759; b[2] = 0.96900 * b[2] + w * 0.1538520;
        b[3] = 0.86650 * b[3] + w * 0.3104856; b[4] = 0.55000 * b[4] + w * 0.5329522; b[5] = -0.7616 * b[5] - w * 0.0168980;
        pk = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362) * 0.11; b[6] = w * 0.115926;
        h[i] = t > 0.035 ? pk * gx_exp(-2.0 * t) : 0;
    }
    bq_lp(&l1, 2200, 0.70710678); bq_lp(&l2, 4000, 0.70710678); bq_hp(&hp, 60, 0.70710678);
    for (i = 0; i < IR_LEN; i++) h[i] = 1.6 * bq_run(&hp, bq_run(&l2, bq_run(&l1, h[i])));
    h[5280] += 0.5; h[11520] += 0.3; h[22560] += 0.18;
    for (i = 0; i < IR_LEN; i++) s += gx_fabs(h[i]);
    for (i = 0; i < IR_LEN; i++) h[i] /= s;
    return h;
}
/* prepara tabelas para FFT de tamanho n (potência de 2); 0 se faltar memória */
static int gx_conv_init(int n) {
    double *ir; int i;
    if (gx_fn == n) return 1;
    if (gx_fn) { gfx_free(gx_cs); gfx_free(gx_sn); gfx_free(gx_hre); gfx_free(gx_him); gx_fn = 0; }
    gx_cs = gfx_alloc((u32)n / 2 * sizeof(double)); gx_sn = gfx_alloc((u32)n / 2 * sizeof(double));
    gx_hre = gfx_alloc((u32)n * sizeof(double)); gx_him = gfx_alloc((u32)n * sizeof(double));
    if (!gx_cs || !gx_sn || !gx_hre || !gx_him || !(ir = gx_make_ir())) return 0;
    for (i = 0; i < n / 2; i++) { gx_cs[i] = gx_cos(2 * GX_PI * i / n); gx_sn[i] = gx_sin(2 * GX_PI * i / n); }
    gx_fn = n;
    for (i = 0; i < IR_LEN; i++) gx_hre[i] = ir[i];
    gfx_free(ir);
    gx_fft(gx_hre, gx_him, n, 0);
    return 1;
}
/* wet = x * IR (mesmo comprimento de x) */
static double *gx_convolve(const double *x, int n) {
    int N = 1, i; double *re, *im, *w;
    while (N < n + IR_LEN) N <<= 1;
    if (!gx_conv_init(N)) return 0;
    re = gfx_alloc((u32)N * sizeof(double)); im = gfx_alloc((u32)N * sizeof(double));
    if (!re || !im) { if (re) gfx_free(re); return 0; }
    for (i = 0; i < n; i++) re[i] = x[i];
    gx_fft(re, im, N, 0);
    for (i = 0; i < N; i++) {
        double r = re[i] * gx_hre[i] - im[i] * gx_him[i], m = re[i] * gx_him[i] + im[i] * gx_hre[i];
        re[i] = r; im[i] = m;
    }
    gx_fft(re, im, N, 1);
    w = gfx_alloc((u32)n * sizeof(double));
    if (w) for (i = 0; i < n; i++) w[i] = re[i] / N;
    gfx_free(re); gfx_free(im);
    return w;
}

/* ---------- categorias ---------- */
enum { GX_ARMA = 1, GX_LEVE, GX_LOOP, GX_CORPO, GX_MEC, GX_ESTRONDO, GX_IMPACTO, GX_CRIATURA, GX_PASSO, GX_AMBIENTE, GX_MUSICA };
static int gx_isloop, gx_is3d, gx_pulado, gx_forca_mono, gx_amb_st;   /* o .SFX do som tem "loop" (definido pelo gx_pod antes do gx_process) */
static const struct { const char *nome; int cat; } GX_SONS[] = {
    /* armas do jogador e explosões: corpo + impacto grave + cauda */
    {"45.WAV", GX_ARMA}, {"SHOTGUN.WAV", GX_ARMA}, {"SHOTGUN-X3.WAV", GX_ARMA}, {"ELEPHANTGUN.WAV", GX_ARMA},
    {"M-GUN-T.WAV", GX_ARMA}, {"TURRET-TAIL.WAV", GX_ARMA},
    {"WP_FIRESTAFF_EXPLO.WAV", GX_ARMA}, {"WP_STORM_HIT1.WAV", GX_ARMA}, {"WP_STORM_HIT2.WAV", GX_ARMA},
    /* armas de fogo do BW III: gravações já brilhantes e com estrondo longo; com o excitador cheio e o compressor
       o fim do disparo virava um chiado ("gás"). Excitador leve e decaimento limitado ao do original. */
    {"WP_FLINTLOCK.WAV", GX_ESTRONDO}, {"WP_BLUNDERBUS.WAV", GX_ESTRONDO},
    /* tiros de inimigos, rifle com silenciador, cajados: corpo + cauda */
    {"LSML-SHOT1.WAV", GX_LEVE}, {"LSML-SHOT2.WAV", GX_LEVE}, {"LMED-SHOT1.WAV", GX_LEVE}, {"LMED-SHOT2.WAV", GX_LEVE},
    {"LBIG-SHOT1.WAV", GX_LEVE}, {"LBIG-SHOT2.WAV", GX_LEVE}, {"RIFLE-SILENCER.WAV", GX_LEVE},
    {"WP_FIRESTAFF.WAV", GX_LEVE}, {"WP_FIRESTAFF2.WAV", GX_LEVE}, {"WP_LIGHTNINGSTAFF.WAV", GX_LEVE},
    {"WP_HOLYSTAFF.WAV", GX_LEVE}, {"WP_BURNSTAFF.WAV", GX_LEVE},
    /* loops (rajada, torreta, cajados contínuos): só corpo, processado em ciclo para a emenda não estalar */
    {"M-GUN1.WAV", GX_LOOP}, {"TURRET-LOOP.WAV", GX_LOOP}, {"WP_FIRESTAFF_LOOP.WAV", GX_LOOP}, {"WP_LIGHTNINGSTAFF_LOOP.WAV", GX_LOOP},
    /* lança-chamas: só corpo */
    {"FL-THROW.WAV", GX_CORPO},
    /* mecânica: engatilhar, sem munição, coronhada */
    {"45-DRY-0.WAV", GX_MEC}, {"SHOTGUN-COCK.WAV", GX_MEC}, {"SHOTGUN-NOAMMO.WAV", GX_MEC}, {"WP_NOAMMO.WAV", GX_MEC},
    {"RIFLEBUTT01.WAV", GX_MEC},
};
/* efeitos em geral, pelo nome (sem extensão, maiúsculo): impactos, criaturas e passos; falas, música e loops ficam fora */
static int gx_tem(const char *s, const char *k) {
    const char *a, *c;
    for (; *s; s++) { for (a = k, c = s; *a && *c == *a; a++, c++) {} if (!*a) return 1; }
    return 0;
}
static int gx_cat_efeito(const char *b) {
    static char u[64]; int i, n, d0;
    static const char *const EXC[] = { "LOOP", "AMB-CUE", "MUSIC", "TAUNT", "CHILD", "LAUGH", 0 };
    static const char *const IMP[] = { "DOOR", "SLAM", "BUST", "CRASH", "BREAK", "SMASH", "SHATTER", "BUMP", "PUNCH", "KICK", "THUD",
        "STOMP", "EXPLO", "BOOM", "THUNDER", "CAVE-IN", "CRUSHER", "BRICK", "AXE-MEAT", "AXE-WOOD", "CHEST-OPEN", "COFFIN", "GATE",
        "GLASS", "-FALL", "FALL-", "LEVER", "CRYPTTRAP", "BENDBARS", "IMPACT", "BODY", 0 };
    static const char *const CRI[] = { "ATTACK", "-DIE", "_DIE", "HURT", "ROAR", "GROWL", "HOWL", "SNARL", "ALERT", "SCREAM", "DAMAGE",
        "GROAN", "-BITE", 0 };
    for (n = 0; b[n] && b[n] != '.' && n < 63; n++) u[n] = (char)(b[n] >= 'a' && b[n] <= 'z' ? b[n] - 32 : b[n]);
    u[n] = 0;
    if (n < 2) return 0;
    /* música: CUE12 (Nocturne), AMB-CUE3 (BW I), ...MUSIC... (BW I/II), XBLAIRMENU */
    if ((u[0] == 'C' && u[1] == 'U' && u[2] == 'E' && u[3] >= '0' && u[3] <= '9') || gx_tem(u, "AMB-CUE") || gx_tem(u, "MUSIC")
        || gx_tem(u, "BLAIRMENU")) return GX_MUSICA;
    if (u[0] == 'A' && u[1] >= '0' && u[1] <= '9' && u[2] == 'S') return 0;                    /* falas A2S2_... */
    if (u[0] == 'A' && u[1] == 'R' && u[2] >= '0' && u[2] <= '9') return 0;
    if (n > 2 && ((u[n - 2] == 'E' && u[n - 1] == 'Q') || (n > 3 && u[n - 3] == 'R' && u[n - 2] == 'E' && u[n - 1] == 'V'))) return 0;
    for (i = 0; EXC[i]; i++) if (gx_tem(u, EXC[i])) return 0;
    if (gx_tem(u, "STEP") || gx_tem(u, "FOOT")) return GX_PASSO;
    {   /* clima e ambiente: vento, chuva, água, grilos, fogo, fundos de floresta/cidade/caverna */
        static const char *const AMB[] = { "WIND", "RIVER", "WATERFALL", "WATER-", "CRICKET", "AMB-FOREST", "AMB-TOWN",
            "FOREST-AMB", "FOREST-NIGHT-AMB", "ROOFTOP-AMB", "CAVE-AMB", "ENV-FIRE", "ENV-FLAME", "ENV-TORCH", 0 };
        if (u[0] == 'F' && u[1] == 'I' && u[2] == 'R' && u[3] == 'E' && u[4] == '0') return GX_AMBIENTE;   /* FIRE01L... */
        if ((u[0] == 'R' && u[1] == 'A' && u[2] == 'I' && u[3] == 'N') || gx_tem(u, "-RAIN")) return GX_AMBIENTE;   /* não TRAIN */
        for (i = 0; AMB[i]; i++) if (gx_tem(u, AMB[i])) return GX_AMBIENTE;
    }
    for (i = 0; IMP[i]; i++) if (gx_tem(u, IMP[i])) return GX_IMPACTO;
    for (i = 0; i + 3 <= n; i++)   /* ...HIT01, GH-HITS, -HIT */
        if (u[i] == 'H' && u[i + 1] == 'I' && u[i + 2] == 'T') { d0 = u[i + 3]; if ((d0 >= '0' && d0 <= '9') || d0 == 'S' || (i && u[i - 1] == '-')) return GX_IMPACTO; }
    for (i = 0; CRI[i]; i++) if (gx_tem(u, CRI[i])) return GX_CRIATURA;
    return 0;
}
static int gx_cat(const char *full) {
    const char *b = full, *q; unsigned i;
    for (q = full; *q; q++) if (*q == '\\' || *q == '/') b = q + 1;
    for (i = 0; i < sizeof GX_SONS / sizeof GX_SONS[0]; i++) {
        const char *a = GX_SONS[i].nome, *c = b;
        while (*a && (*c == *a || (*c >= 'a' && *c <= 'z' && *c - 32 == *a))) { a++; c++; }
        if (!*a && !*c) return GX_SONS[i].cat;
    }
    for (q = b; *q && *q != '.'; q++);
    if (!(q[0] == '.' && (q[1] | 32) == 'w' && (q[2] | 32) == 'a' && (q[3] | 32) == 'v' && !q[4])) return 0;   /* só .WAV (não os .SFX) */
    return gx_cat_efeito(b);
}

static void gx_corpo(double *x, int n, double exc) {
    gx_bq f; int i;
    bq_hp(&f, 25, 0.70710678); bq_buf(&f, x, n);
    bq_peak(&f, 220, 1.0, -3); bq_buf(&f, x, n);
    bq_peak(&f, 3000, 1.0, 4); bq_buf(&f, x, n);
    bq_peak(&f, 6500, 1.2, 3); bq_buf(&f, x, n);
    gx_exciter(x, n, exc, 8.0, 5000);
    for (i = 0; i < n; i++) x[i] = 0.7 * gx_tanh(x[i] / 0.7);
    gx_comp(x, n, 0.12, 4, 4, 120, 2);
}

/* GX_ESTRONDO: o compressor achata a dinâmica e, em disparos com estrondo longo (bacamarte do BW III), o corpo
   depois do ataque subia 10+ dB e virava um "chiado de gás". Aqui o decaimento do som processado (relativo ao pico) não pode
   passar de +4 dB acima do decaimento do original; o ataque (até 80 ms após o pico) fica intacto. */
#define DC_W 480
static void gx_decay(const double *o, double *y, int m) {
    int F = m / DC_W, f, pk = 0, k; double *eo, *ep, *g, mo = 0, mp = 0, tol = gx_db(4), gs = 1;
    if (F < 4) return;
    eo = gfx_alloc((u32)F * 3 * sizeof(double));
    if (!eo) return;
    ep = eo + F; g = ep + F;
    for (f = 0; f < F; f++) {
        double so = 0, sp = 0;
        for (k = f * DC_W; k < (f + 1) * DC_W; k++) { so += o[k] * o[k]; sp += y[k] * y[k]; }
        eo[f] = gx_sqrt(so / DC_W); ep[f] = gx_sqrt(sp / DC_W);
        if (f * DC_W < SR * 3 / 10) { if (eo[f] > mo) { mo = eo[f]; pk = f; } if (ep[f] > mp) mp = ep[f]; }
    }
    if (mo <= 0 || mp <= 0) { gfx_free(eo); return; }
    for (f = 0; f < F; f++) {
        double t = 1;
        if (f >= pk + 8 && ep[f] > 0) { double al = eo[f] / mo * tol, pr = ep[f] / mp; if (pr > al) t = al / pr; }
        gs = t < gs ? gs + (t - gs) * 0.5 : gs + (t - gs) * 0.2;   /* suaviza entre janelas de 10 ms */
        g[f] = gs;
    }
    for (k = 0; k < m; k++) {   /* interpolação linear entre os centros das janelas */
        double pos = (double)k / DC_W - 0.5, fr; int a = (int)gx_floor(pos);
        if (a < 0) { y[k] *= g[0]; continue; }
        if (a >= F - 1) { y[k] *= g[F - 1]; continue; }
        fr = pos - a; y[k] *= g[a] + (g[a + 1] - g[a]) * fr;
    }
    gfx_free(eo);
}

/* processa um WAV (PCM 8/16 bits) e devolve um WAV novo 48 kHz mono 16 bits; 0 se não suportado/sem memória */
static u8 *gx_process(const u8 *w, u32 wn, int cat, u32 *outn) {
    u32 q = 12, fmt = 0, ch = 0, sr = 0, bits = 0, dn = 0, cl, i; const u8 *dp = 0;
    double *x, *y, *z = 0, *st = 0, ro, g; int n, m, a, b, L, k, nc; u8 *o;
    if (wn < 12 || !meq(w, (const u8 *)"RIFF", 4) || !meq(w + 8, (const u8 *)"WAVE", 4)) return 0;
    while (q + 8 <= wn) {
        memcpy(&cl, w + q + 4, 4);
        if (meq(w + q, (const u8 *)"fmt ", 4) && cl >= 16) {
            fmt = w[q + 8] | w[q + 9] << 8; ch = w[q + 10] | w[q + 11] << 8; memcpy(&sr, w + q + 12, 4); bits = w[q + 22] | w[q + 23] << 8;
        } else if (meq(w + q, (const u8 *)"data", 4)) { dp = w + q + 8; dn = cl > wn - q - 8 ? wn - q - 8 : cl; break; }
        q += 8 + cl + (cl & 1);
    }
    if (!dp || fmt != 1 || (bits != 8 && bits != 16) || ch < 1 || ch > 2 || sr < 8000 || sr > SR) return 0;
    if (cat == GX_MUSICA && ch == 2) { gx_pulado = 1; return 0; }   /* música já estéreo: fica como está */
    n = (int)(dn / (bits / 8) / ch);
    if (n < 16) return 0;
    if (!(x = gfx_alloc((u32)n * 3 * sizeof(double)))) return 0;
    for (k = 0; k < n; k++) {
        double s = 0; u32 c;
        for (c = 0; c < ch; c++) s += bits == 16 ? (double)(short)(dp[(k * ch + c) * 2] | dp[(k * ch + c) * 2 + 1] << 8) / 32768.0
                                                 : ((double)dp[k * ch + c] - 128.0) / 128.0;
        x[k] = s / ch;
    }
    ro = gx_rms(x, n);
    if (cat == GX_LOOP || ((cat == GX_AMBIENTE || cat == GX_MUSICA) && gx_isloop)) { for (k = 0; k < n; k++) x[n + k] = x[2 * n + k] = x[k]; L = 3 * n; } else L = n;
    y = gx_resample(x, L, (int)sr, &m);
    gfx_free(x);
    if (!y) return 0;
    if (cat == GX_MUSICA) {   /* música: corpo, brilho leve, mesmo volume; estéreo de Lauridsen se não for som 3D */
        gx_bq f;
        bq_hp(&f, 25, 0.70710678); bq_buf(&f, y, m);
        bq_lshelf(&f, 100, 0.7, 2); bq_buf(&f, y, m);
        gx_exciter(y, m, 0.8, 5.0, 5000);
        if (gx_isloop) { a = gx_round((double)n * SR / sr); b = 2 * a; if (b > m) b = m; } else { a = 0; b = m; }
        g = ro / (gx_rms(y + a, b - a) + 1e-12); for (k = 0; k < m; k++) y[k] *= g;
        if (!gx_is3d && !gx_forca_mono) {   /* y2 = música atrasada 15 ms, sem grave (< 250 Hz fica no centro), 40% ; L = y + d, R = y - d */
            int dl = SR * 15 / 1000; double *d2 = gfx_alloc((u32)m * sizeof(double)), pk = 0;
            if (!d2) { gfx_free(y); return 0; }
            for (k = 0; k < m; k++) d2[k] = k >= dl ? y[k - dl] : (gx_isloop ? y[k - dl + m] : 0);
            bq_hp(&f, 250, 0.70710678); bq_buf(&f, d2, m);
            for (k = 0; k < m; k++) d2[k] *= 0.4;
            for (k = 0; k < m; k++) { double l = y[k] + d2[k], r = y[k] - d2[k]; if (gx_fabs(l) > pk) pk = gx_fabs(l); if (gx_fabs(r) > pk) pk = gx_fabs(r); }
            if (pk > 0.966) { g = 0.966 / pk; for (k = 0; k < m; k++) { y[k] *= g; d2[k] *= g; } }
            st = d2;
        } else gx_limit(y, m, 0.966, 14, 60);
    } else if (cat == GX_AMBIENTE) {   /* clima/ambiente: só corpo e grave; nada de agudos (é ruído) nem compressão */
        gx_bq f;
        bq_hp(&f, 30, 0.70710678); bq_buf(&f, y, m);
        bq_lshelf(&f, 150, 0.7, 3); bq_buf(&f, y, m);
        bq_peak(&f, 6000, 0.8, -1); bq_buf(&f, y, m);
        if (gx_isloop) { a = gx_round((double)n * SR / sr); b = 2 * a; if (b > m) b = m; } else { a = 0; b = m; }
        g = ro / (gx_rms(y + a, b - a) + 1e-12); for (k = 0; k < m; k++) y[k] *= g;
        gx_limit(y, m, 0.966, 14, 60);
        if (gx_amb_st && gx_isloop && b - a > SR / 2) {   /* envolvente (só com DSOAL): R = mesmo loop deslocado de meio ciclo (sem correlação, mesmo timbre) */
            int len = b - a, h = len / 2; double *d2 = gfx_alloc((u32)m * sizeof(double));
            if (!d2) { gfx_free(y); return 0; }
            for (k = a; k < b; k++) { double l = y[k], r = y[a + (k - a + h) % len]; d2[k] = (l - r) * 0.5; }
            for (k = a; k < b; k++) y[k] -= d2[k];   /* y = (l + r)/2 ; st = (l - r)/2 */
            st = d2;
        }
    } else if (cat >= GX_IMPACTO) {   /* efeitos: corpo/peso sem realce de agudos nem cauda (o reverb por cenário dá o espaço) */
        gx_bq f;
        bq_hp(&f, cat == GX_IMPACTO ? 25 : 30, 0.70710678); bq_buf(&f, y, m);
        if (cat == GX_IMPACTO) {
            bq_lshelf(&f, 90, 0.8, 5); bq_buf(&f, y, m);
            bq_peak(&f, 250, 1.0, -2); bq_buf(&f, y, m);
            bq_peak(&f, 3500, 1.0, 1.5); bq_buf(&f, y, m);
            gx_comp(y, m, 0.25, 2.5, 5, 100, 1);
        } else if (cat == GX_CRIATURA) {
            bq_lshelf(&f, 120, 0.8, 3); bq_buf(&f, y, m);
            bq_peak(&f, 300, 1.0, -1.5); bq_buf(&f, y, m);
            bq_peak(&f, 2500, 1.0, 2); bq_buf(&f, y, m);
            gx_comp(y, m, 0.25, 2, 5, 120, 1);
        } else {
            bq_lshelf(&f, 100, 0.8, 3); bq_buf(&f, y, m);
            bq_peak(&f, 300, 1.0, -1); bq_buf(&f, y, m);
        }
        a = 0; b = m;
        g = ro / (gx_rms(y, m) + 1e-12) * gx_db(cat == GX_PASSO ? 0.5 : 1); for (k = 0; k < m; k++) y[k] *= g;
        gx_limit(y, m, 0.966, 14, 60);
    } else if (cat == GX_MEC) {
        gx_bq f;
        bq_hp(&f, 40, 0.70710678); bq_buf(&f, y, m);
        bq_peak(&f, 3500, 1.0, 2); bq_buf(&f, y, m);
        gx_exciter(y, m, 1.5, 5.0, 6000);
        a = 0; b = m;
        g = ro / (gx_rms(y, m) + 1e-12) * gx_db(1); for (k = 0; k < m; k++) y[k] *= g;
        gx_limit(y, m, 0.944, 24, 50);
    } else if (cat == GX_LOOP || cat == GX_CORPO) {
        gx_bq f;
        gx_corpo(y, m, 3.0);
        bq_lshelf(&f, 80, 0.8, 6); bq_buf(&f, y, m);
        if (cat == GX_LOOP) { a = gx_round((double)n * SR / sr); b = 2 * a; if (b > m) b = m; } else { a = 0; b = m; }
        g = ro / (gx_rms(y + a, b - a) + 1e-12) * gx_db(3); for (k = 0; k < m; k++) y[k] *= g;
        gx_limit(y, m, 0.966, 14, 60);
    } else {
        int arma = cat == GX_ARMA || cat == GX_ESTRONDO;
        int pad = arma ? (int)(2.6 * SR) : (int)(2.2 * SR), M = m + pad; double *wet, wmix = arma ? 2.2 : 1.6;
        if (!(z = gfx_alloc((u32)M * sizeof(double)))) { gfx_free(y); return 0; }
        for (k = 0; k < m; k++) z[k] = y[k];
        gfx_free(y); y = z;
        if (cat == GX_ESTRONDO) {
            double *yo = gfx_alloc((u32)m * sizeof(double));
            if (!yo) { gfx_free(y); return 0; }
            for (k = 0; k < m; k++) yo[k] = y[k];
            gx_corpo(y, m, 0.8);
            gx_decay(yo, y, m);
            gfx_free(yo);
        } else gx_corpo(y, m, 3.0);
        if (arma)   /* impacto grave: varredura 120->40 Hz, ~70 ms */
            for (k = 0; k < (int)(0.45 * SR); k++) {
                double t = (double)k / SR, at = t * 400 < 1 ? t * 400 : 1;
                y[k] += 0.55 * gx_sin(2 * GX_PI * (40 * t + (80.0 / 30) * (1 - gx_exp(-30 * t)))) * gx_exp(-t * 14) * at;
            }
        if (!(wet = gx_convolve(y, M))) { gfx_free(y); return 0; }
        for (k = 0; k < M; k++) y[k] += wmix * wet[k];
        gfx_free(wet);
        m = M;
        g = ro / (gx_rms(y, m) + 1e-12) * gx_db(3); for (k = 0; k < m; k++) y[k] *= g;
        gx_limit(y, m, 0.966, 14, 60);
        a = 0; b = m;
        {   /* corta o fim abaixo de -66 dB (RMS em janelas de 20 ms, como o silenceremove) */
            double th = gx_db(-66); th *= th;
            while (b > a + 960) { double s = 0; for (k = b - 960; k < b; k++) s += y[k] * y[k]; if (s / 960 >= th) break; b -= 480; }
        }
    }
    nc = st ? 2 : 1;
    *outn = 44 + (u32)(b - a) * 2 * nc;
    if (!(o = gfx_alloc(*outn))) { gfx_free(y); if (st) gfx_free(st); return 0; }
    memcpy(o, "RIFF", 4); i = *outn - 8; memcpy(o + 4, &i, 4); memcpy(o + 8, "WAVEfmt ", 8);
    i = 16; memcpy(o + 16, &i, 4); o[20] = 1; o[22] = (u8)nc; i = SR; memcpy(o + 24, &i, 4); i = SR * 2 * nc; memcpy(o + 28, &i, 4); o[32] = (u8)(2 * nc); o[34] = 16;
    memcpy(o + 36, "data", 4); i = (u32)(b - a) * 2 * nc; memcpy(o + 40, &i, 4);
    for (k = a; k < b; k++) {
        int c;
        for (c = 0; c < nc; c++) {
            double v = st ? (c == 0 ? y[k] + st[k] : y[k] - st[k]) : y[k];
            int s = gx_round(v * 32767.0); u8 *q = o + 44 + ((k - a) * nc + c) * 2;
            if (s > 32767) s = 32767; if (s < -32768) s = -32768;
            q[0] = (u8)s; q[1] = (u8)(s >> 8);
        }
    }
    gfx_free(y); if (st) gfx_free(st);
    return o;
}

/* ---------- falas (MP3 -> WAV tratado) ----------
   O carregador de diálogos (SCScript::dbLoad) procura "sound\<fala>.wav" antes de "<fala>.mp3" nos quatro jogos.
   O patcher decodifica cada fala (minimp3, CC0), trata a voz na taxa original e grava um WAV; na tabela do .POD o nome
   FALA.MP3 vira FALA.WAV (mesmo tamanho; o MP3 continua no arquivo). Volume: cada fala vai para a mediana do .POD. */
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_SIMD
#include "third/minimp3.h"
/* decodifica para mono double; devolve n amostras (0 se falhar); *hz = taxa */
static double *gx_mp3(const u8 *b, u32 n, int *ns, int *hz) {
    static mp3dec_t dec; static short pcm[MINIMP3_MAX_SAMPLES_PER_FRAME]; mp3dec_frame_info_t fi;
    u32 q = 0; int tot = 0, k, s; double *x; *ns = 0; *hz = 0;
    mp3dec_init(&dec);
    while (q < n) { s = mp3dec_decode_frame(&dec, b + q, (int)(n - q), 0, &fi); if (!fi.frame_bytes) break; q += fi.frame_bytes; tot += s; if (s && !*hz) *hz = fi.hz; }
    if (tot <= 0 || *hz < 8000 || *hz > SR || !(x = gfx_alloc((u32)tot * sizeof(double) + 16))) return 0;
    mp3dec_init(&dec); q = 0; tot = 0;
    while (q < n) {
        s = mp3dec_decode_frame(&dec, b + q, (int)(n - q), pcm, &fi);
        if (!fi.frame_bytes) break;
        q += fi.frame_bytes;
        for (k = 0; k < s; k++) x[tot + k] = fi.channels == 2 ? (pcm[2 * k] + pcm[2 * k + 1]) / 65536.0 : pcm[k] / 32768.0;
        tot += s;
    }
    *ns = tot; return x;
}
/* RMS só dos trechos com voz (janelas de 20 ms acima de -45 dB) */
static double gx_rms_voz(const double *x, int n, int hz) {
    int w = hz / 50, k, j; double th = gx_db(-45), s = 0; int c = 0;
    th *= th;
    for (k = 0; k + w <= n; k += w) { double e = 0; for (j = k; j < k + w; j++) e += x[j] * x[j]; e /= w; if (e > th) { s += e; c++; } }
    return c ? gx_sqrt(s / c) : 0;
}
static double gx_fala_alvo;   /* RMS de voz alvo (mediana do .POD) */
static int gx_falas, gx_nfala;   /* liga o tratamento de falas; falas trocadas no último .POD */
static u8 *gx_fala(const u8 *b, u32 bn, u32 *outn) {
    int n, hz, k; double *x = gx_mp3(b, bn, &n, &hz), g, v; gx_bq f; u8 *o; u32 i;
    if (!x) return 0;
    gx_sr = hz;
    bq_hp(&f, 80, 0.70710678); bq_buf(&f, x, n);
    bq_peak(&f, 250, 1.0, -2.5); bq_buf(&f, x, n);
    if (hz >= 16000) { bq_peak(&f, 3000, 0.9, 3); bq_buf(&f, x, n); }
    gx_comp(x, n, 0.25, 2.5, 5, 150, 1);
    v = gx_rms_voz(x, n, hz);
    g = v > 0 && gx_fala_alvo > 0 ? gx_fala_alvo / v : 1;
    if (g > gx_db(9)) g = gx_db(9); if (g < gx_db(-9)) g = gx_db(-9);
    for (k = 0; k < n; k++) x[k] *= g;
    gx_limit(x, n, 0.95, hz / 2000 + 1, 60);
    gx_sr = SR;
    *outn = 44 + (u32)n * 2;
    if (!(o = gfx_alloc(*outn))) { gfx_free(x); return 0; }
    memcpy(o, "RIFF", 4); i = *outn - 8; memcpy(o + 4, &i, 4); memcpy(o + 8, "WAVEfmt ", 8);
    i = 16; memcpy(o + 16, &i, 4); o[20] = 1; o[22] = 1; i = (u32)hz; memcpy(o + 24, &i, 4); i = (u32)hz * 2; memcpy(o + 28, &i, 4); o[32] = 2; o[34] = 16;
    memcpy(o + 36, "data", 4); i = (u32)n * 2; memcpy(o + 40, &i, 4);
    for (k = 0; k < n; k++) { int s = gx_round(x[k] * 32767.0); if (s > 32767) s = 32767; if (s < -32768) s = -32768; o[44 + k * 2] = (u8)s; o[45 + k * 2] = (u8)(s >> 8); }
    gfx_free(x);
    return o;
}

/* ---------- reverb por câmera (arquivos .SET) ----------
   Cada câmera fixa tem uma linha "reverbPreset" (índice EAX 1.0 de 0 a 26) no .SET do cenário; o jogo troca o reverb
   ao trocar de câmera, mas só 61 das 1534 câmeras do Nocturne tinham um valor. A tabela (recurso, tools/reverb_*.txt)
   traz "JOGO,CENARIO,camera,preset" escolhidos olhando o fundo de cada câmera; só câmeras com 0 são alteradas. */
static const char *gx_rvtab; static u32 gx_rvn; static char gx_jogo; static int gx_nset;
static int gx_ieq(const u8 *a, const u8 *b, u32 n) { u32 i; for (i = 0; i < n; i++) { u8 x = a[i], y = b[i]; if (x >= 'a' && x <= 'z') x -= 32; if (y >= 'a' && y <= 'z') y -= 32; if (x != y) return 0; } return 1; }
/* procura "J,SET,cam," na tabela; devolve o preset ou -1 */
static int gx_rvfind(const u8 *set, u32 sl, const u8 *cam, u32 cl) {
    const u8 *t = (const u8 *)gx_rvtab, *e = t + gx_rvn;
    while (t < e) {
        const u8 *l = t; while (t < e && *t != '\n') t++;
        if (t - l > sl + cl + 4 && l[0] == (u8)gx_jogo && l[1] == ',' && gx_ieq(l + 2, set, sl) && l[2 + sl] == ','
            && gx_ieq(l + 3 + sl, cam, cl) && l[3 + sl + cl] == ',') {
            const u8 *q = l + 4 + sl + cl; int v = 0;
            while (q < t && *q >= '0' && *q <= '9') v = v * 10 + (*q++ - '0');
            return v <= 26 ? v : -1;
        }
        t++;
    }
    return -1;
}
/* reescreve o .SET; 0 se nada mudou */
static u8 *gx_reverb(const u8 *b, u32 n, const u8 *set, u32 sl, u32 *on, int *mud) {
    u8 *o = gfx_alloc(n + 4096), *w = o; const u8 *p = b, *e = b + n, *cam = 0; u32 cl = 0; int prox = 0, nomecam = 0;
    *mud = 0;
    if (!o) return 0;
    while (p < e) {
        const u8 *l = p, *f; u32 ll; while (p < e && *p != '\n') p++;
        f = p; while (f > l && (f[-1] == '\r' || f[-1] == ' ')) f--;
        ll = (u32)(f - l);
        if (nomecam) { cam = l; cl = ll; nomecam = 0; }
        if (prox && cam && ll == 1 && l[0] == '0' && (u32)(w - o) + 8 < n + 4096) {
            int v = gx_rvfind(set, sl, cam, cl);
            if (v > 0) {
                if (v >= 10) *w++ = (u8)('0' + v / 10);
                *w++ = (u8)('0' + v % 10);
                memcpy(w, f, (u32)(p - f)); w += p - f;   /* mantém \r */
                if (p < e) *w++ = *p++;
                (*mud)++; prox = 0; continue;
            }
        }
        prox = ll == 12 && meq(l, (const u8 *)"reverbPreset", 12);
        if (ll >= 14 && meq(l, (const u8 *)"-- camera name", 14)) nomecam = 1;
        if ((u32)(w - o) + (p - l) + 1 > n + 4096) { gfx_free(o); return 0; }
        memcpy(w, l, (u32)(p - l)); w += p - l;
        if (p < e) *w++ = *p++;
    }
    if (!*mud) { gfx_free(o); return 0; }
    *on = (u32)(w - o); return o;
}

/* ---------- .POD (POD2): aplicar / desfazer ---------- */
/* resultado: >=0 sons trocados; -1 não é POD2; -2 erro de leitura/escrita; -3 sem memória */
static int gx_pod(void *h, const char *side, int restore_only, int *falhas, int *cams) {
    u8 hdr[96], *tab, *orig = 0, *nt = 0, *str = 0, *sc, *conv = 0; u32 n, tn, sz, sn, i, maxno = 0, scn, cur, osz, nren = 0, scl;
    int troc = 0, fpod = 0;
    *falhas = 0; *cams = 0; gx_nset = 0; gx_nfala = 0;
    if (!gfx_rd(h, 0, hdr, 96) || !meq(hdr, (const u8 *)"POD2", 4)) return -1;
    memcpy(&n, hdr + 88, 4);
    if (n == 0 || n > 200000) return -1;
    tn = n * 20;
    if (!(tab = gfx_alloc(tn))) return -3;
    if (!gfx_rd(h, 96, tab, tn)) { gfx_free(tab); return -2; }
    sz = gfx_size(h);
    /* desfaz a aplicação anterior, se a tabela atual for a que gravamos */
    if ((sc = gfx_readfile(side, &scn))) {
        /* NFS1: "NFS1" osz n | tabela original | tabela nova
           NFS2: "NFS2" osz n nren | tabela original | tabela nova | nren x (posição u32, 4 bytes originais do nome) */
        u32 hl = 0, nr = 0, k;
        if (scn == 12 + 2 * tn && meq(sc, (const u8 *)"NFS1", 4)) hl = 12;
        else if (scn >= 16 + 2 * tn && meq(sc, (const u8 *)"NFS2", 4)) { memcpy(&nr, sc + 12, 4); if (scn == 16 + 2 * tn + nr * 8) hl = 16; }
        if (hl && meq(sc + 8, (const u8 *)&n, 4)) {
            memcpy(&osz, sc + 4, 4);
            if (meq(tab, sc + hl + tn, tn) || meq(tab, sc + hl, tn)) {
                if (!gfx_wr(h, 96, sc + hl, tn) || osz > sz || !gfx_trunc(h, osz)) { gfx_free(sc); gfx_free(tab); return -2; }
                for (k = 0; k < nr; k++) { u32 po; memcpy(&po, sc + hl + 2 * tn + k * 8, 4); if (po + 4 <= osz) gfx_wr(h, po, sc + hl + 2 * tn + k * 8 + 4, 4); }
                memcpy(tab, sc + hl, tn); sz = osz;
            }
        }
        if (!hl) { gfx_free(sc); gfx_free(tab); return -4; }   /* formato desconhecido (versão mais nova do fix?): não mexe */
        gfx_free(sc); gfx_delete(side);
    }
    if (restore_only) { gfx_free(tab); return 0; }
    for (i = 0; i < n; i++) { u32 no; memcpy(&no, tab + i * 20, 4); if (no > maxno) maxno = no; }
    sn = maxno + 300;
    if (96 + tn + sn > sz) sn = sz - 96 - tn;
    if (!(str = gfx_alloc(sn + 1)) || !(orig = gfx_alloc(tn)) || !(nt = gfx_alloc(tn))) { troc = -3; goto fim; }
    if (!gfx_rd(h, 96 + tn, str, sn)) { troc = -2; goto fim; }
    memcpy(orig, tab, tn); memcpy(nt, tab, tn);
    /* grava o arquivo de desfazer antes de mexer no .POD */
    if (!(sc = gfx_alloc(16 + 2 * tn + n * 8))) { troc = -3; goto fim; }
    memcpy(sc, "NFS2", 4); memcpy(sc + 4, &sz, 4); memcpy(sc + 8, &n, 4); memcpy(sc + 12, &nren, 4); memcpy(sc + 16, orig, tn);
    /* .POD de falas (50+ MP3): alvo de volume = mediana do RMS de voz de até ~150 falas */
    if (gx_falas) {
        u32 nm3 = 0, step, c = 0; static double med[160];
        for (i = 1; i < n; i++) { u32 no; memcpy(&no, tab + i * 20, 4); if (no + 4 < sn) { u32 e = no; while (e < sn && str[e]) e++; if (e < sn && e - no > 4 && gx_ieq(str + e - 4, (const u8 *)".MP3", 4)) nm3++; } }
        if (nm3 >= 50) {
            fpod = 1; step = nm3 / 150 + 1;
            for (i = 1, nm3 = 0; i < n && c < 160; i++) {
                u32 no, esz, eoff, e; memcpy(&no, tab + i * 20, 4); memcpy(&esz, tab + i * 20 + 4, 4); memcpy(&eoff, tab + i * 20 + 8, 4);
                if (no + 4 >= sn) continue;
                e = no; while (e < sn && str[e]) e++;
                if (!(e < sn && e - no > 4 && gx_ieq(str + e - 4, (const u8 *)".MP3", 4))) continue;
                if (nm3++ % step || !esz || esz > 16u << 20 || eoff > sz || esz > sz - eoff) continue;
                {   u8 *w = gfx_alloc(esz); int ns, hz; double *x, v;
                    if (!w) continue;
                    if (gfx_rd(h, eoff, w, esz) && (x = gx_mp3(w, esz, &ns, &hz))) { v = gx_rms_voz(x, ns, hz); if (v > 0) med[c++] = v; gfx_free(x); }
                    gfx_free(w);
                }
            }
            {   u32 a, b2; for (a = 1; a < c; a++) { double t = med[a]; for (b2 = a; b2 > 0 && med[b2 - 1] > t; b2--) med[b2] = med[b2 - 1]; med[b2] = t; } }
            gx_fala_alvo = c ? med[c / 2] : 0;
            if (!c || !(conv = gfx_alloc(n))) fpod = 0;
        }
    }
    cur = sz;
    for (i = 0; i < n; i++) {
        u32 no, esz, eoff, on; int cat; u8 *w, *o;
        memcpy(&no, tab + i * 20, 4); memcpy(&esz, tab + i * 20 + 4, 4); memcpy(&eoff, tab + i * 20 + 8, 4);
        if (no >= sn) continue;
        { u32 e = no; while (e < sn && str[e]) e++; if (e >= sn) continue; }
        /* o item 0 nunca sai do lugar: o jogo calcula o tamanho da tabela de nomes pelo deslocamento dele
           (CPodFile::mount: off0 - 0x60 - 20n, exige n <= x <= 256n); reposicionado, o .POD não monta ("Can't mount") */
        if (i == 0) continue;
        {   /* .SET de cenário com tabela de reverb? */
            const u8 *nm = str + no, *b = nm, *q;
            for (q = nm; *q; q++) if (*q == '\\' || *q == '/') b = q + 1;
            cat = 0;
            if (fpod && q - b > 4 && gx_ieq(q - 4, (const u8 *)".MP3", 4)) {
                u8 *w; u32 po = 96 + tn + (u32)(q - str) - 3;
                if (esz == 0 || esz > 16u << 20 || eoff > sz || esz > sz - eoff || !(w = gfx_alloc(esz))) { (*falhas)++; continue; }
                if (!gfx_rd(h, eoff, w, esz)) { gfx_free(w); (*falhas)++; continue; }
                o = gx_fala(w, esz, &on);
                gfx_free(w);
                if (!o) { (*falhas)++; continue; }
                memcpy(sc + 16 + 2 * tn + nren * 8, &po, 4); memcpy(sc + 16 + 2 * tn + nren * 8 + 4, q - 3, 3); sc[16 + 2 * tn + nren * 8 + 7] = 0;
                nren++; gx_nfala++; conv[i] = 1;
                goto grava;
            }
            if (gx_rvtab && q - b > 4 && gx_ieq(q - 4, (const u8 *)".SET", 4)) cat = -1;
            else if (!(cat = gx_cat((const char *)nm))) continue;
            if (cat == -1) {
                int mud; u8 *w;
                if (esz == 0 || esz > 16u << 20 || eoff > sz || esz > sz - eoff || !(w = gfx_alloc(esz))) { (*falhas)++; continue; }
                if (!gfx_rd(h, eoff, w, esz)) { gfx_free(w); (*falhas)++; continue; }
                o = gx_reverb(w, esz, b, (u32)(q - b - 4), &on, &mud);
                gfx_free(w);
                if (!o) continue;
                *cams += mud; gx_nset++;
                goto grava;
            }
        }
        if (esz == 0 || esz > 64u << 20 || eoff > sz || esz > sz - eoff) { (*falhas)++; continue; }
        if (!(w = gfx_alloc(esz))) { (*falhas)++; continue; }
        if (!gfx_rd(h, eoff, w, esz)) { gfx_free(w); (*falhas)++; continue; }
        gx_isloop = 0; gx_is3d = 0; gx_pulado = 0;
        if (cat == GX_AMBIENTE || cat == GX_MUSICA) {   /* procura <mesmo nome>.SFX e vê se tem "loop" */
            const u8 *nm = str + no; u32 nl = 0, j; while (nm[nl]) nl++;
            for (j = 0; j < n && nl > 4; j++) {
                u32 n2, s2, o2; const u8 *m2;
                memcpy(&n2, tab + j * 20, 4); memcpy(&s2, tab + j * 20 + 4, 4); memcpy(&o2, tab + j * 20 + 8, 4);
                if (n2 >= sn) continue;
                m2 = str + n2;
                if (gx_ieq(m2, nm, nl - 3) && gx_ieq(m2 + nl - 3, (const u8 *)"SFX", 3) && !m2[nl] && s2 && s2 < 4096 && o2 <= sz && s2 <= sz - o2) {
                    static u8 t[4096]; u32 q2;
                    if (gfx_rd(h, o2, t, s2)) for (q2 = 0; q2 + 4 <= s2; q2++) {
                        if (gx_ieq(t + q2, (const u8 *)"loop", 4)) gx_isloop = 1;
                        if (q2 + 7 <= s2 && (gx_ieq(t + q2, (const u8 *)"refDist", 7) || gx_ieq(t + q2, (const u8 *)"minDist", 7))) gx_is3d = 1;
                    }
                    break;
                }
            }
        }
        o = gx_process(w, esz, cat, &on);
        gfx_free(w);
        if (!o) { if (!gx_pulado) (*falhas)++; continue; }
    grava:
        if (troc == 0 && !gfx_writefile(side, sc, 16 + 2 * tn)) { gfx_free(o); troc = -2; break; }   /* 1º som: a tabela nova é gravada no fim */
        if (!gfx_wr(h, cur, o, on)) { gfx_free(o); troc = -2; break; }
        memcpy(nt + i * 20 + 4, &on, 4); memcpy(nt + i * 20 + 8, &cur, 4);
        cur += on; troc++;
        gfx_free(o);
    }
    /* falas convertidas: o .SFX delas traz "length = N" (necessário para MP3); com WAV o motor já sabe a duração e
       trata a repetição como erro fatal ("Length ... already known", sndmain 688) -> vira "//length" */
    if (troc > 0 && conv) {
        u32 j, k;
        for (j = 1; j < n && troc > 0; j++) {
            u32 nj, sj, oj, ej, on; const u8 *mj; u8 *w, *o;
            memcpy(&nj, tab + j * 20, 4); memcpy(&sj, tab + j * 20 + 4, 4); memcpy(&oj, tab + j * 20 + 8, 4);
            if (nj >= sn) continue;
            mj = str + nj; ej = 0; while (nj + ej < sn && mj[ej]) ej++;
            if (ej < 5 || !gx_ieq(mj + ej - 4, (const u8 *)".SFX", 4) || !sj || sj > 4096 || oj > sz || sj > sz - oj) continue;
            for (k = 1; k < n; k++) {
                u32 nk, ek; const u8 *mk;
                if (!conv[k]) continue;
                memcpy(&nk, tab + k * 20, 4); mk = str + nk; ek = 0; while (nk + ek < sn && mk[ek]) ek++;
                if (ek == ej && gx_ieq(mk, mj, ej - 3)) break;
            }
            if (k >= n || !(w = gfx_alloc(sj)) || !(o = gfx_alloc(sj * 3 + 8))) continue;
            if (gfx_rd(h, oj, w, sj)) {
                u32 a2, b2 = 0; int ini = 1;
                for (a2 = 0; a2 < sj; a2++) {
                    if (ini && a2 + 6 <= sj && gx_ieq(w + a2, (const u8 *)"length", 6)) { o[b2++] = '/'; o[b2++] = '/'; }
                    ini = w[a2] == '\n' || (ini && (w[a2] == ' ' || w[a2] == '\t'));
                    o[b2++] = w[a2];
                }
                on = b2;
                if (!gfx_wr(h, cur, o, on)) troc = -2;
                else { memcpy(nt + j * 20 + 4, &on, 4); memcpy(nt + j * 20 + 8, &cur, 4); cur += on; }
            }
            gfx_free(w); gfx_free(o);
        }
    }
    if (conv) gfx_free(conv);
    if (troc > 0) {
        memcpy(sc + 16 + tn, nt, tn); memcpy(sc + 12, &nren, 4); scl = 16 + 2 * tn + nren * 8;
        if (!gfx_writefile(side, sc, scl) || !gfx_wr(h, 96, nt, tn)) troc = -2;
        else for (i = 0; i < nren; i++) {   /* FALA.MP3 -> FALA.WAV (mesma caixa das letras) */
            u32 po; u8 *ob = sc + 16 + 2 * tn + i * 8 + 4, nb[3];
            memcpy(&po, sc + 16 + 2 * tn + i * 8, 4);
            nb[0] = ob[0] >= 'a' ? 'w' : 'W'; nb[1] = ob[1] >= 'a' ? 'a' : 'A'; nb[2] = ob[2] >= 'a' ? 'v' : 'V';
            if (!gfx_wr(h, po, nb, 3)) { troc = -2; break; }
        }
    } else if (troc == -2) {   /* falhou no meio: volta ao tamanho original */
        gfx_trunc(h, sz); gfx_delete(side);
    }
    gfx_free(sc);
fim:
    if (str) gfx_free(str);
    if (orig) gfx_free(orig);
    if (nt) gfx_free(nt);
    gfx_free(tab);
    return troc;
}
