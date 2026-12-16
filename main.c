// OptiJack: parche de rendimiento para Jak and Daxter Collection (PS Vita).
// Version actual: Jak 1 (US 1.00, NID de modulo 0x109D6AD5).
//
// Los puntos de parche (FB y FPS) fueron identificados en el binario original y
// coinciden con el patchlist de VitaGrafix (Electry, GPLv3): este plugin aplica
// el mismo tipo de parche pero sin depender de VitaGrafix.
//
// Config opcional: ux0:data/optijack/config.txt  ->  fps=30  fb=640x368  vsync=1  clock=1  diag=0
#include <taihen.h>
#include <vitasdk.h>

#define JAK1_NID   0x109D6AD5
#define DIR_PATH   "ux0:data/optijack"
#define CFG_PATH   DIR_PATH "/config.txt"
#define LOG_PATH   DIR_PATH "/log.txt"
#define CB_OFFSET  0x41126   // callback de pantalla (seg 0), solo para medir

static SceUID inj[8];
static int ninj = 0;
static tai_hook_ref_t ref_cb;
static SceUID hook_cb = -1;

void tsamp_start(void);
void tsamp_stop(void);
void tsamp_dump(void);
extern volatile uint32_t oj_s7;
int prof_init_one(SceUID modid, const char *name);
void prof_init(SceUID modid);
void prof_release(void);
void prof_dump(uint32_t frames);
static int cfg_lod_milli = 0;   /* 0 = no tocar; si no, multiplicador x1000 (500 = 0.5) */
#define LOD_VAR_ADDR 0x81d0c614u   /* get-lod-dist-mul devuelve 1.0 / *LOD_VAR */
static int cfg_sym = 0, cfg_ocean_off = 0, cfg_ring = 0;
static int cfg_cull = 0;
static uint32_t dhist[5], dskip;
static int cfg_prof = 0, cfg_thr = 0, cfg_clock = 1, clock_done = 0;
static int cfg_fps = 30, cfg_w = 640, cfg_h = 368, cfg_diag = 0, cfg_vsync = 1;

void ojlog(const char *s);
static void logline(const char *s) {
  SceUID fd = sceIoOpen(LOG_PATH, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
  if (fd >= 0) { sceIoWrite(fd, s, sceClibStrnlen(s, 400)); sceIoClose(fd); }
}
void ojlog(const char *s) { logline(s); }
#define LOGF(...) do { char _b[220]; sceClibSnprintf(_b, sizeof(_b), __VA_ARGS__); logline(_b); } while (0)

// ---------- configuracion ----------
static int read_file(const char *path, char *buf, int max) {
  SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
  if (fd < 0) return -1;
  int n = sceIoRead(fd, buf, max - 1);
  sceIoClose(fd);
  if (n < 0) n = 0;
  buf[n] = 0;
  return n;
}
static int parse_int(const char *p, const char **end) {
  int v = 0;
  while (*p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; }
  if (end) *end = p;
  return v;
}
static const char *find_key(const char *buf, const char *key) {
  int kl = sceClibStrnlen(key, 16);
  for (const char *p = buf; *p; p++)
    if ((p == buf || p[-1] == '\n') && sceClibStrncmp(p, key, kl) == 0) return p + kl;
  return 0;
}
static void load_config(void) {
  char buf[256];
  if (read_file(CFG_PATH, buf, sizeof(buf)) < 0) {
    SceUID fd = sceIoOpen(CFG_PATH, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
    if (fd >= 0) {
      const char *d = "fps=30\nfb=640x368\nvsync=1\nclock=1\ndiag=0\n";
      sceIoWrite(fd, d, sceClibStrnlen(d, 100));
      sceIoClose(fd);
    }
    return;
  }
  const char *p;
  if ((p = find_key(buf, "fps="))) {
    int v = parse_int(p, 0);
    if (v == 20 || v == 30 || v == 60) cfg_fps = v;
  }
  if ((p = find_key(buf, "fb="))) {
    if (p[0] == 'o' || p[0] == 'O') { cfg_w = 0; cfg_h = 0; }
    else {
      const char *e;
      int w = parse_int(p, &e);
      if (*e == 'x') {
        int h = parse_int(e + 1, 0);
        w &= ~15; h &= ~15;
        if (w >= 160 && w <= 960 && h >= 96 && h <= 544) { cfg_w = w; cfg_h = h; }
      }
    }
  }
  if ((p = find_key(buf, "vsync="))) cfg_vsync = (p[0] != '0');
  if ((p = find_key(buf, "diag="))) cfg_diag = (p[0] == '1');
  if ((p = find_key(buf, "prof="))) cfg_prof = (p[0] == '1');
  if ((p = find_key(buf, "thr="))) cfg_thr = (p[0] == '1');
  if ((p = find_key(buf, "cull="))) { int v = 0; while (p[0] >= '0' && p[0] <= '9') v = v * 10 + (*p++ - '0'); cfg_cull = v; }
  if ((p = find_key(buf, "lod="))) {
    int ip = 0, fr = 0, fd = 0;
    while (p[0] >= '0' && p[0] <= '9') ip = ip * 10 + (*p++ - '0');
    if (p[0] == '.') { p++; while (p[0] >= '0' && p[0] <= '9' && fd < 3) { fr = fr * 10 + (*p++ - '0'); fd++; } }
    while (fd < 3) { fr *= 10; fd++; }
    int milli = ip * 1000 + fr;
    if (milli >= 100 && milli <= 4000) cfg_lod_milli = milli;
  }
  if ((p = find_key(buf, "clock="))) cfg_clock = (p[0] == '1');
  if ((p = find_key(buf, "sym="))) cfg_sym = (p[0] == '1');
  if ((p = find_key(buf, "ring="))) { if (p[0] >= '0' && p[0] <= '2') cfg_ring = p[0] - '0'; }
  if ((p = find_key(buf, "ocean="))) cfg_ocean_off = (p[0] == 'o' || p[0] == '0');
}

// ---------- parches ----------
static uint8_t pb_w[4], pb_h[4], pb_a[2], pb_b[2], pb_c[2];

static void enc_movw(uint8_t *o, int rd, uint16_t imm) {
  uint16_t hw1 = 0xF240 | (((imm >> 11) & 1) << 10) | ((imm >> 12) & 0xF);
  uint16_t hw2 = (((imm >> 8) & 7) << 12) | (rd << 8) | (imm & 0xFF);
  o[0] = hw1 & 0xFF; o[1] = hw1 >> 8; o[2] = hw2 & 0xFF; o[3] = hw2 >> 8;
}

// movs.w r0,#imm (Thumb-2, inmediato modificado: (0x80|b) rotado a la derecha). Devuelve 0 si no se puede codificar.
static int enc_movs_w(uint8_t *o, uint32_t imm) {
  for (int rot = 8; rot < 32; rot++)
    for (uint32_t b = 0; b < 128; b++) {
      uint32_t v = 0x80 | b;
      uint32_t r = (v >> rot) | (v << (32 - rot));
      if (r != imm) continue;
      uint32_t imm12 = ((uint32_t)rot << 7) | b;
      uint16_t hw1 = 0xF05F | (((imm12 >> 11) & 1) << 10);
      uint16_t hw2 = (((imm12 >> 8) & 7) << 12) | (imm12 & 0xFF);
      o[0] = hw1 & 0xFF; o[1] = hw1 >> 8; o[2] = hw2 & 0xFF; o[3] = hw2 >> 8;
      return 1;
    }
  return 0;
}

static void inject(SceUID modid, uint32_t off, const void *data, uint32_t size) {
  SceUID r = taiInjectData(modid, 0, off, data, size);
  if (ninj < 8) inj[ninj++] = r;
  LOGF("parche off=%x size=%u -> %x\n", off, size, r);
}

// ---------- medicion (diag=1) ----------
static uint64_t last_t = 0;
static uint32_t frames = 0, sum_us = 0, max_us = 0, last_iv = 99, last_nb = 99;
static uint32_t bucket[4];
static tai_hook_ref_t ref_draw;
static SceUID hook_draw = -1;
static uint32_t draws = 0, draw_us = 0;

static int draw_hook(void *ctx, int prim, int idxfmt, const void *idx, unsigned int cnt) {
  if (cnt <= 6) dhist[0]++; else if (cnt <= 18) dhist[1]++; else if (cnt <= 60) dhist[2]++; else if (cnt <= 300) dhist[3]++; else dhist[4]++;
  if (cfg_cull && (int)cnt <= cfg_cull && prim == SCE_GXM_PRIMITIVE_TRIANGLES) { dskip++; return 0; }
  uint32_t t0 = sceKernelGetProcessTimeLow();
  int r = TAI_CONTINUE(int, ref_draw, ctx, prim, idxfmt, idx, cnt);
  draw_us += sceKernelGetProcessTimeLow() - t0;
  draws++;
  return r;
}


/* ---- medicion de llamadas de estado GXM (hasta 4 argumentos, pasan tal cual) ---- */
static uint32_t g_cnt[5], g_us[5];
#define NG 5 /* 0=texturas 1=programas 2=uniformes 3=streams 4=otros */
#define SHOOK(n, nid, grp) \
  static tai_hook_ref_t r_##n; static SceUID h_##n = -1; \
  static int f_##n(int a, int b, int c, int d) { \
    uint32_t t = sceKernelGetProcessTimeLow(); \
    int r = TAI_CONTINUE(int, r_##n, a, b, c, d); \
    g_us[grp] += sceKernelGetProcessTimeLow() - t; g_cnt[grp]++; return r; }
SHOOK(ftex, 0x29C34DF5, 0)
SHOOK(vtex, 0x9EB4380F, 0)
SHOOK(fprog, 0xAD2F48D9, 1)
SHOOK(vprog, 0x31FF8ABD, 1)
SHOOK(fub, 0xEA0FC310, 2)
SHOOK(vub, 0xC68015E4, 2)
SHOOK(rfub, 0x7B1FABB6, 2)
SHOOK(rvub, 0x97118913, 2)
SHOOK(vstr, 0x895DF2E9, 3)
SHOOK(cull, 0xE1CA72AE, 4)
SHOOK(dfunc, 0x14BD831F, 4)
SHOOK(fpoly, 0xFD93209D, 4)
SHOOK(bpoly, 0xF66EC6FE, 4)
#define HINST(n, nid) h_##n = taiHookFunctionImport(&r_##n, TAI_MAIN_MODULE, TAI_ANY_LIBRARY, nid, f_##n)
#define HREL(n) if (h_##n >= 0) taiHookRelease(h_##n, r_##n)



static void apply_lod(int log) {
  volatile float *v = (volatile float *)LOD_VAR_ADDR;
  float cur = *v;
  if (log) LOGF("lod: variable actual=%d/1000 (get-lod-dist-mul=%d/1000)\n", (int)(cur * 1000.0f), cur > 0.0f ? (int)(1000.0f / cur) : -1);
  if (cfg_lod_milli) {
    *v = 1000.0f / (float)cfg_lod_milli;
    if (log) LOGF("lod: multiplicador pedido=%d/1000 -> variable=%d/1000\n", cfg_lod_milli, (int)(*v * 1000.0f));
  }
}


// valor de un simbolo de GOAL = *(u32*)(s7 + offset)
static void sym_dump(void) {
  uint32_t s7 = oj_s7;
  if (s7 < 0x80000000u || (s7 & 3)) { LOGF("sym: s7 no capturado (%x)\n", s7); return; }
  const struct { const char *n; uint32_t off; } S[] = {
    {"*ocean-off*", 0x3f8}, {"*ocean-mid-off*", 0x14f8}, {"*ocean-near-off*", 0x4a0},
    {"*particles-flag*", 0xc880}, {"*sky-drawn*", 0x4a68}, {"*cloud-drawn*", 0xc180},
    {"*display-perf-stats*", 0x4a60}, {"*display-profile*", 0x55c0}, {"*invert-camera-x*", 0x5af8},
    {"#t?(else)", 0x5ae8} };
  LOGF("sym: s7=%x  [s7-8]=%x [s7+0]=%x [s7+8]=%x\n", s7, *(volatile uint32_t *)(s7 - 8), *(volatile uint32_t *)s7, *(volatile uint32_t *)(s7 + 8));
  for (unsigned i = 0; i < sizeof(S) / sizeof(S[0]); i++)
    LOGF("sym: %s @+%x = %x  (+4:%x)\n", S[i].n, S[i].off, *(volatile uint32_t *)(s7 + S[i].off), *(volatile uint32_t *)(s7 + S[i].off + 4));
}
static void sym_apply(void) {
  uint32_t s7 = oj_s7;
  if (s7 < 0x80000000u || (s7 & 3)) return;
  if (cfg_ocean_off) {
    /* #f = s7, #t = s7 + 8 (medido en el log) */
    *(volatile uint32_t *)(s7 + 0x3f8) = s7 + 8;
    *(volatile uint32_t *)(s7 + 0x14f8) = s7 + 8;
    *(volatile uint32_t *)(s7 + 0x4a0) = s7 + 8;
  }
}

static int clock_tick = 0;
static int lod_tick = 0, sym_dumped = 0, sym_wait = 0;
static void apply_clock(void) {
  int a = scePowerSetArmClockFrequency(444);
  int b = scePowerSetBusClockFrequency(222);
  int g = scePowerSetGpuClockFrequency(222);
  int x = scePowerSetGpuXbarClockFrequency(166);
  LOGF("reloj: cpu444=%x bus222=%x gpu222=%x xbar166=%x -> ahora cpu=%d bus=%d gpu=%d xbar=%d\n", a, b, g, x,
       scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(), scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency());
}

static int cb_hook(const void *data) {
  uint64_t now = sceKernelGetProcessTimeWide();
  if (cfg_clock && !clock_done && ++clock_tick == 120) { clock_done = 1; apply_clock(); }
  if (cfg_sym && !sym_dumped && oj_s7 && ++sym_wait >= 180) { sym_dumped = 1; sym_dump(); }   /* ~3-6 s despues de entrar al mundo */
  if (cfg_sym && sym_dumped && lod_tick % 30 == 0) sym_apply();
  if (++lod_tick == 120) apply_lod(1); else if (cfg_lod_milli && lod_tick % 60 == 0) apply_lod(0);
  if (data) { last_iv = ((const uint32_t *)data)[1]; last_nb = ((const uint32_t *)data)[2]; }
  if (last_t) {
    uint32_t d = (uint32_t)(now - last_t);
    sum_us += d; if (d > max_us) max_us = d;
    if (d <= 20000) bucket[0]++;
    else if (d <= 36000) bucket[1]++;
    else if (d <= 53000) bucket[2]++;
    else bucket[3]++;
    if (cfg_diag && ++frames >= 300) {
      uint32_t avg = sum_us / frames;
      LOGF("t=%us iv=%u avg_us=%u max_us=%u fps_x10=%u dr=%u dus=%u | <=20ms:%u <=36ms:%u <=53ms:%u >53ms:%u\n",
           (unsigned)(now / 1000000), last_iv, avg, max_us, (avg ? 10000000u / avg : 0),
           draws / frames, draw_us / frames, bucket[0], bucket[1], bucket[2], bucket[3]);
      LOGF("   estado/frame (n,us): tex=%u,%u prog=%u,%u unif=%u,%u strm=%u,%u otros=%u,%u\n",
           g_cnt[0]/frames, g_us[0]/frames, g_cnt[1]/frames, g_us[1]/frames, g_cnt[2]/frames, g_us[2]/frames,
           g_cnt[3]/frames, g_us[3]/frames, g_cnt[4]/frames, g_us[4]/frames);
      for (int i = 0; i < NG; i++) g_cnt[i] = g_us[i] = 0;
      LOGF("   dibujos por tamano/frame (indices): <=6:%u <=18:%u <=60:%u <=300:%u >300:%u omitidos=%u\n",
           dhist[0]/frames, dhist[1]/frames, dhist[2]/frames, dhist[3]/frames, dhist[4]/frames, dskip/frames);
      for (int i = 0; i < 5; i++) dhist[i] = 0;
      dskip = 0;
      if (cfg_prof) prof_dump(frames);
      if (cfg_thr) tsamp_dump();
      draws = 0; draw_us = 0;
      frames = 0; sum_us = 0; max_us = 0;
      bucket[0] = bucket[1] = bucket[2] = bucket[3] = 0;
    }
  }
  last_t = now;
  return TAI_CONTINUE(int, ref_cb, data);
}

void _start() __attribute__((weak, alias("module_start")));
int module_start(SceSize args, const void *argp) {
  tai_module_info_t info;
  info.size = sizeof(info);
  if (taiGetModuleInfo(TAI_MAIN_MODULE, &info) < 0) return SCE_KERNEL_START_SUCCESS;
  if (info.module_nid != JAK1_NID) return SCE_KERNEL_START_SUCCESS;  // lanzador u otro juego: no tocar

  sceIoMkdir(DIR_PATH, 0777);
  load_config();
  LOGF("--- OptiJack iniciado (Jak 1) fps=%d fb=%dx%d vsync=%d diag=%d ---\n", cfg_fps, cfg_w, cfg_h, cfg_vsync, cfg_diag);

  SceKernelModuleInfo mi;
  mi.size = sizeof(mi);
  if (sceKernelGetModuleInfo(info.modid, &mi) < 0) { logline("no se pudo leer el modulo\n"); return SCE_KERNEL_START_SUCCESS; }
  volatile uint8_t *base = (volatile uint8_t *)mi.segments[0].vaddr;

  // FPS: tope de vsync (original = 3 vblanks = 20 fps)
  int vblank = (cfg_fps == 60) ? 1 : (cfg_fps == 30) ? 2 : 3;
  if (vblank != 3) {
    uint16_t a = *(volatile uint16_t *)(base + 0x1B4B8);
    uint16_t b = *(volatile uint16_t *)(base + 0x1BA2E);
    if (a == 0x2003 && b == 0x2102) {
      uint16_t na = 0x2000 | vblank;                // movs r0,#vblank
      uint16_t nb = 0x2100 | (vblank - 1);          // movs r1,#vblank-1
      pb_a[0] = na & 0xFF; pb_a[1] = na >> 8;
      pb_b[0] = nb & 0xFF; pb_b[1] = nb >> 8;
      inject(info.modid, 0x1B4B8, pb_a, 2);
      inject(info.modid, 0x1BA2E, pb_b, 2);
    } else LOGF("FPS: bytes inesperados %x %x, no se parchea\n", a, b);
  }

  // FB: resolucion del framebuffer (original 720x408)
  if (cfg_w > 0) {
    uint16_t w1 = *(volatile uint16_t *)(base + 0x1B250);
    uint16_t h1 = *(volatile uint16_t *)(base + 0x1B260);
    if (w1 == 0xF45F && h1 == 0xF45F) {
      enc_movw(pb_w, 0, cfg_w);
      enc_movw(pb_h, 0, cfg_h);
      inject(info.modid, 0x1B250, pb_w, 4);
      inject(info.modid, 0x1B260, pb_h, 4);
    } else LOGF("FB: bytes inesperados %x %x, no se parchea\n", w1, h1);
  }


  // RING: buferes de comandos de la GPU (el juego usa los minimos del SDK: VDM 128K, vertices 2M, fragmentos 512K)
  if (cfg_ring) {
    static const struct { uint32_t off, orig_hw1, orig_hw2, v1, v2; const char *n; } R[] = {
      {0x3dca2, 0xF45F, 0x00A0, 0xC00000, 0x1800000, "pool"},
      {0x3dcba, 0xF45F, 0x1000, 0x400000, 0x800000, "vertex"},
      {0x3dcc6, 0xF45F, 0x3000, 0x80000, 0x100000, "vdm"},
      {0x3dcd2, 0xF45F, 0x2000, 0x100000, 0x200000, "fragment"} };
    int ok = 1;
    for (int i = 0; i < 4; i++)
      if (*(volatile uint16_t *)(base + R[i].off) != R[i].orig_hw1 || *(volatile uint16_t *)(base + R[i].off + 2) != R[i].orig_hw2) ok = 0;
    if (!ok) LOGF("RING: bytes inesperados, no se parchea\n");
    else {
      static uint8_t rb[4][4];
      for (int i = 0; i < 4; i++) {
        uint32_t v = cfg_ring == 1 ? R[i].v1 : R[i].v2;
        if (!enc_movs_w(rb[i], v)) { LOGF("RING: no se puede codificar %x\n", v); continue; }
        LOGF("RING %s -> %x\n", R[i].n, v);
        inject(info.modid, R[i].off, rb[i], 4);
      }
    }
  }

  // VSYNC off: el juego muestra cada frame en cuanto termina (con tearing) en vez de esperar
  // al siguiente refresco. Evita que un frame de 36 ms se muestre a 50 ms (20 fps).
  if (!cfg_vsync) {
    uint16_t s1 = *(volatile uint16_t *)(base + 0x411B4);
    uint16_t s2 = *(volatile uint16_t *)(base + 0x411C6);
    if (s1 == 0x2101 && s2 == 0x2101) {
      pb_c[0] = 0x00; pb_c[1] = 0x21;               // movs r1,#0 (SETBUF_IMMEDIATE)
      inject(info.modid, 0x411B4, pb_c, 2);
      inject(info.modid, 0x411C6, pb_c, 2);
    } else LOGF("VSYNC: bytes inesperados %x %x, no se parchea\n", s1, s2);
  }

  if (cfg_clock) apply_clock();

  if ((cfg_diag || cfg_lod_milli || cfg_sym) && *(volatile uint16_t *)(base + CB_OFFSET) == 0xB570) {
    hook_cb = taiHookFunctionOffset(&ref_cb, info.modid, 0, CB_OFFSET, 1, cb_hook);
    LOGF("medicion activa hook=%x\n", hook_cb);
    if (cfg_sym && !cfg_prof) prof_init_one(info.modid, "background__finish-background");
    if (cfg_diag) {
    hook_draw = taiHookFunctionImport(&ref_draw, TAI_MAIN_MODULE, TAI_ANY_LIBRARY, 0xBC059AFC, draw_hook);
    LOGF("medicion dibujos hook=%x\n", hook_draw);
    if (cfg_prof) prof_init(info.modid);
    if (cfg_thr) tsamp_start();
    HINST(ftex, 0x29C34DF5);
    HINST(vtex, 0x9EB4380F);
    HINST(fprog, 0xAD2F48D9);
    HINST(vprog, 0x31FF8ABD);
    HINST(fub, 0xEA0FC310);
    HINST(vub, 0xC68015E4);
    HINST(rfub, 0x7B1FABB6);
    HINST(rvub, 0x97118913);
    HINST(vstr, 0x895DF2E9);
    HINST(cull, 0xE1CA72AE);
    HINST(dfunc, 0x14BD831F);
    HINST(fpoly, 0xFD93209D);
    HINST(bpoly, 0xF66EC6FE);
    }
  }
  return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize args, const void *argp) {
  if (cfg_thr) tsamp_stop();
  if (cfg_prof || cfg_sym) prof_release();
  if (hook_cb >= 0) taiHookRelease(hook_cb, ref_cb);
  if (hook_draw >= 0) taiHookRelease(hook_draw, ref_draw);
  HREL(ftex);
  HREL(vtex);
  HREL(fprog);
  HREL(vprog);
  HREL(fub);
  HREL(vub);
  HREL(rfub);
  HREL(rvub);
  HREL(vstr);
  HREL(cull);
  HREL(dfunc);
  HREL(fpoly);
  HREL(bpoly);
  for (int i = 0; i < ninj; i++) if (inj[i] >= 0) taiInjectRelease(inj[i]);
  return SCE_KERNEL_STOP_SUCCESS;
}
