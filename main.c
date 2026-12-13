// JakDiag v2: mide frames de Jak 1. NO modifica el juego.
#include <taihen.h>
#include <vitasdk.h>

#define LOG_PATH "ux0:data/jakdiag.txt"
#define MOD_NAME "Jak1_retail_psp2"
#define CB_OFFSET 0x41126   // callback de pantalla (seg 0)

static tai_hook_ref_t ref_cb;
static SceUID hook_cb = -1;

static uint64_t last_t = 0;
static uint32_t frames = 0, sum_us = 0, max_us = 0;
static uint32_t bucket[4];
static uint32_t last_iv = 99, last_nb = 99;

static void logline(const char *s) {
  SceUID fd = sceIoOpen(LOG_PATH, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
  if (fd >= 0) { sceIoWrite(fd, s, sceClibStrnlen(s, 400)); sceIoClose(fd); }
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
    frames++;
    if (frames >= 300) {
      char buf[300];
      uint32_t avg = sum_us / frames;
      sceClibSnprintf(buf, sizeof(buf),
        "t=%us iv=%u nb=%u avg_us=%u max_us=%u fps_x10=%u | <=20ms:%u <=36ms:%u <=53ms:%u >53ms:%u\n",
        (unsigned)(now / 1000000), last_iv, last_nb, avg, max_us, (avg ? 10000000u / avg : 0),
        bucket[0], bucket[1], bucket[2], bucket[3]);
      logline(buf);
      frames = 0; sum_us = 0; max_us = 0;
      bucket[0] = bucket[1] = bucket[2] = bucket[3] = 0;
    }
  }
  last_t = now;
  return TAI_CONTINUE(int, ref_cb, data);
}

static int watcher(SceSize args, void *argp) {
  tai_module_info_t info;
  for (;;) {
    info.size = sizeof(info);
    if (taiGetModuleInfo(MOD_NAME, &info) >= 0) break;
    sceKernelDelayThread(500000);
  }
  SceKernelModuleInfo mi;
  mi.size = sizeof(mi);
  int r = sceKernelGetModuleInfo(info.modid, &mi);
  char b[160];
  sceClibSnprintf(b, sizeof(b), "Jak1 cargado modid=%x info=%x seg0=%x\n",
                  info.modid, r, (unsigned)mi.segments[0].vaddr);
  logline(b);
  if (r >= 0) {
    uint16_t *p = (uint16_t *)((uint32_t)mi.segments[0].vaddr + CB_OFFSET);
    if (*p == 0xB570) {
      hook_cb = taiHookFunctionOffset(&ref_cb, info.modid, 0, CB_OFFSET, 1, cb_hook);
      sceClibSnprintf(b, sizeof(b), "hook callback = %x\n", hook_cb);
    } else {
      sceClibSnprintf(b, sizeof(b), "version distinta, bytes=%x\n", *p);
    }
    logline(b);
  }
  return 0;
}

void _start() __attribute__((weak, alias("module_start")));
int module_start(SceSize args, const void *argp) {
  logline("--- JakDiag v2 iniciado ---\n");
  SceUID th = sceKernelCreateThread("jakdiag", watcher, 0x40, 0x10000, 0, 0, NULL);
  if (th >= 0) sceKernelStartThread(th, 0, NULL);
  return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize args, const void *argp) {
  if (hook_cb >= 0) taiHookRelease(hook_cb, ref_cb);
  return SCE_KERNEL_STOP_SUCCESS;
}
