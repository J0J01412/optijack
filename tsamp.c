// OptiJack - muestreo de hilos: cada ~1 ms mira que hilos del juego estan corriendo en los 4 nucleos.
#include <vitasdk.h>
extern void ojlog(const char *s);
#define LG(...) do { char _b[200]; sceClibSnprintf(_b, sizeof(_b), __VA_ARGS__); ojlog(_b); } while (0)

#define MAXT 24
static volatile uint32_t tid_[MAXT], hits[MAXT], total;
static volatile int run = 0;
static SceUID th = -1;

static int sampler(SceSize a, void *p) {
  SceUID pid = sceKernelGetProcessId();
  while (run) {
    static union { SceKernelThreadRunStatus s; uint8_t raw[512]; } u;
    SceKernelThreadRunStatus st;
    __builtin_memset(u.raw, 0, sizeof(u.raw));
    u.s.size = sizeof(SceKernelThreadRunStatus);
    if (sceKernelGetThreadRunStatus(sceKernelGetThreadId(), &u.s) >= 0) {
      st = u.s;
      for (int c = 0; c < 4; c++) {
        total++;
        if (st.cpuInfo[c].processId != pid || st.cpuInfo[c].threadId <= 0) continue;
        uint32_t t = (uint32_t)st.cpuInfo[c].threadId;
        int i;
        for (i = 0; i < MAXT; i++) { if (tid_[i] == t) break; if (!tid_[i]) { tid_[i] = t; break; } }
        if (i < MAXT) hits[i]++;
      }
    }
    sceKernelDelayThread(500);
  }
  return 0;
}

void tsamp_start(void) {
  run = 1;
  th = sceKernelCreateThread("oj_samp", sampler, 0x10000100, 0x4000, 0, 0, 0);
  if (th >= 0) sceKernelStartThread(th, 0, 0);
  LG("hilos: muestreo %s\n", th >= 0 ? "activo" : "fallo");
}
void tsamp_stop(void) { run = 0; }

// porcentaje de uso (de un nucleo) por hilo en la ventana; total = muestras de nucleos
void tsamp_dump(void) {
  uint32_t tot = total ? total : 1;
  for (int i = 0; i < MAXT && tid_[i]; i++) {
    if (hits[i] * 1000 / tot < 5) { hits[i] = 0; continue; }   // menos de 0.5% de 4 nucleos
    SceKernelThreadInfo info; info.size = sizeof(info);
    const char *nm = "?"; int pr = 0;
    if (sceKernelGetThreadInfo(tid_[i], &info) >= 0) { nm = info.name; pr = info.currentPriority; }
    LG("   hilo %x %s prio=%d: %u.%u%% de un nucleo\n", tid_[i], nm, pr, hits[i] * 400 / tot, (hits[i] * 4000 / tot) % 10);
    hits[i] = 0;
  }
  total = 0;
}
