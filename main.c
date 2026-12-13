// JakDiag: plugin de diagnostico (NO cambia el juego). Solo registra datos.
#include <taihen.h>
#include <vitasdk.h>
#include <stdio.h>
#include <string.h>

#define LOG_PATH "ux0:data/jakdiag.txt"

static tai_hook_ref_t ref_wait, ref_q;
static SceUID hook_wait = -1, hook_q = -1;

static uint32_t wait_hist[8];      // cuantas veces se pidio esperar N vblanks (N>=7 en [7])
static uint32_t frames = 0, reported = 0;
static uint64_t last_t = 0, sum_us = 0, max_us = 0;

static void logline(const char *s) {
  SceUID fd = sceIoOpen(LOG_PATH, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
  if (fd >= 0) { sceIoWrite(fd, s, strlen(s)); sceIoClose(fd); }
}

static int wait_hook(int vcount) {
  wait_hist[vcount < 0 ? 0 : (vcount > 7 ? 7 : vcount)]++;
  return TAI_CONTINUE(int, ref_wait, vcount);
}

static int queue_hook(void *a, void *b, void *c) {
  uint64_t now = sceKernelGetProcessTimeWide();
  if (last_t) { uint64_t d = now - last_t; sum_us += d; if (d > max_us) max_us = d; frames++; }
  last_t = now;
  if (frames - reported >= 300) {
    char buf[256];
    snprintf(buf, sizeof(buf), "frames=%u avg_ms=%u max_ms=%u fps=%u | wait vblanks: 0=%u 1=%u 2=%u 3=%u 4+=%u\n",
      frames, (unsigned)(sum_us / (frames - reported) / 1000), (unsigned)(max_us / 1000),
      (unsigned)(1000000ULL * (frames - reported) / (sum_us ? sum_us : 1)),
      wait_hist[0], wait_hist[1], wait_hist[2], wait_hist[3], wait_hist[4]+wait_hist[5]+wait_hist[6]+wait_hist[7]);
    logline(buf);
    reported = frames; sum_us = 0; max_us = 0;
  }
  return TAI_CONTINUE(int, ref_q, a, b, c);
}

void _start() __attribute__((weak, alias("module_start")));
int module_start(SceSize args, const void *argp) {
  logline("--- JakDiag iniciado ---\n");
  hook_wait = taiHookFunctionImport(&ref_wait, TAI_MAIN_MODULE, 0x5ED8F994, 0x7D9864A8, wait_hook); // SceDisplay!sceDisplayWaitSetFrameBufMulti
  hook_q    = taiHookFunctionImport(&ref_q,    TAI_MAIN_MODULE, 0xF76B66BD, 0xEC5C26B5, queue_hook); // SceGxm!sceGxmDisplayQueueAddEntry
  char b[96]; snprintf(b, sizeof(b), "hooks: wait=%08x queue=%08x\n", hook_wait, hook_q); logline(b);
  return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize args, const void *argp) {
  if (hook_wait >= 0) taiHookRelease(hook_wait, ref_wait);
  if (hook_q >= 0) taiHookRelease(hook_q, ref_q);
  return SCE_KERNEL_STOP_SUCCESS;
}
