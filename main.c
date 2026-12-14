// OptiJack: parche de rendimiento para Jak and Daxter Collection (PS Vita).
// Version actual: Jak 1 (US 1.00, NID de modulo 0x109D6AD5).
//
// Los puntos de parche (FB y FPS) fueron identificados en el binario original y
// coinciden con el patchlist de VitaGrafix (Electry, GPLv3): este plugin aplica
// el mismo tipo de parche pero sin depender de VitaGrafix.
//
// Config opcional: ux0:data/optijack/config.txt  ->  fps=30  fb=640x368  diag=1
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

static int cfg_fps = 30, cfg_w = 640, cfg_h = 368, cfg_diag = 1, cfg_vsync = 1;

static void logline(const char *s) {
  SceUID fd = sceIoOpen(LOG_PATH, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
  if (fd >= 0) { sceIoWrite(fd, s, sceClibStrnlen(s, 400)); sceIoClose(fd); }
}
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
      const char *d = "fps=30\nfb=640x368\nvsync=1\ndiag=1\n";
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
}

// ---------- parches ----------
static uint8_t pb_w[4], pb_h[4], pb_a[2], pb_b[2], pb_c[2];

static void enc_movw(uint8_t *o, int rd, uint16_t imm) {
  uint16_t hw1 = 0xF240 | (((imm >> 11) & 1) << 10) | ((imm >> 12) & 0xF);
  uint16_t hw2 = (((imm >> 8) & 7) << 12) | (rd << 8) | (imm & 0xFF);
  o[0] = hw1 & 0xFF; o[1] = hw1 >> 8; o[2] = hw2 & 0xFF; o[3] = hw2 >> 8;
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
  uint32_t t0 = sceKernelGetProcessTimeLow();
  int r = TAI_CONTINUE(int, ref_draw, ctx, prim, idxfmt, idx, cnt);
  draw_us += sceKernelGetProcessTimeLow() - t0;
  draws++;
  return r;
}

static int cb_hook(const void *data) {
  uint64_t now = sceKernelGetProcessTimeWide();
  if (data) { last_iv = ((const uint32_t *)data)[1]; last_nb = ((const uint32_t *)data)[2]; }
  if (last_t) {
    uint32_t d = (uint32_t)(now - last_t);
    sum_us += d; if (d > max_us) max_us = d;
    if (d <= 20000) bucket[0]++;
    else if (d <= 36000) bucket[1]++;
    else if (d <= 53000) bucket[2]++;
    else bucket[3]++;
    if (++frames >= 300) {
      uint32_t avg = sum_us / frames;
      LOGF("t=%us iv=%u avg_us=%u max_us=%u fps_x10=%u dr=%u dus=%u | <=20ms:%u <=36ms:%u <=53ms:%u >53ms:%u\n",
           (unsigned)(now / 1000000), last_iv, avg, max_us, (avg ? 10000000u / avg : 0),
           draws / frames, draw_us / frames, bucket[0], bucket[1], bucket[2], bucket[3]);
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

  if (cfg_diag && *(volatile uint16_t *)(base + CB_OFFSET) == 0xB570) {
    hook_cb = taiHookFunctionOffset(&ref_cb, info.modid, 0, CB_OFFSET, 1, cb_hook);
    LOGF("medicion activa hook=%x\n", hook_cb);
    hook_draw = taiHookFunctionImport(&ref_draw, TAI_MAIN_MODULE, TAI_ANY_LIBRARY, 0xBC059AFC, draw_hook);
    LOGF("medicion dibujos hook=%x\n", hook_draw);
  }
  return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize args, const void *argp) {
  if (hook_cb >= 0) taiHookRelease(hook_cb, ref_cb);
  if (hook_draw >= 0) taiHookRelease(hook_draw, ref_draw);
  for (int i = 0; i < ninj; i++) if (inj[i] >= 0) taiInjectRelease(inj[i]);
  return SCE_KERNEL_STOP_SUCCESS;
}
