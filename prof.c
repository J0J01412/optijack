// OptiJack - perfilador por funcion (modo prof=1). Mide cuanto tarda cada funcion nativa de dibujo.
// Cada gancho guarda r0-r3/d0-d7, anota la hora y deja que la funcion original corra tal cual;
// al volver (via prof_exit) mide el tiempo y regresa a quien llamo.
#include <taihen.h>
#include <vitasdk.h>

extern void ojlog(const char *s);
#define LG(...) do { char _b[200]; sceClibSnprintf(_b, sizeof(_b), __VA_ARGS__); ojlog(_b); } while (0)

extern void prof_hook_0(void);
extern void prof_hook_1(void);
extern void prof_hook_2(void);
extern void prof_hook_3(void);
extern void prof_hook_4(void);
extern void prof_hook_5(void);
extern void prof_hook_6(void);
extern void prof_hook_7(void);
extern void prof_hook_8(void);
extern void prof_hook_9(void);
extern void prof_hook_10(void);
extern void prof_hook_11(void);
extern void prof_hook_12(void);
extern void prof_hook_13(void);
extern void prof_hook_14(void);
extern void prof_hook_15(void);
extern void prof_hook_16(void);
extern void prof_hook_17(void);
extern void prof_hook_18(void);
extern void prof_hook_19(void);
extern void prof_hook_20(void);
extern void prof_hook_21(void);
extern void prof_hook_22(void);
extern void prof_hook_23(void);
extern void prof_hook_24(void);

typedef struct { const char *name; uint32_t off; void (*hook)(void); } tgt_t;
static const tgt_t T[] = {
  {"font-h__font-set-tex0", 0x19316, prof_hook_0},
  {"texture__adgif-shader<-texture!", 0x193c8, prof_hook_1},
  {"texture__adgif-shader<-texture-with-update!", 0x19408, prof_hook_2},
  {"dma-buffer__dma-buffer-add-vu-function", 0x19458, prof_hook_3},
  {"drawable__display-sync", 0x19602, prof_hook_4},
  {"drawable__display-frame-start", 0x19620, prof_hook_5},
  {"cam-update__update-camera", 0x1969a, prof_hook_6},
  {"background__finish-background", 0x1974e, prof_hook_7},
  {"tfrag__draw-inline-array-tfrag", 0x19798, prof_hook_8},
  {"level__level__method-id-12", 0x19d4a, prof_hook_9},
  {"tfrag__add-tfrag-mtx-0", 0x19898, prof_hook_10},
  {"tfrag__add-tfrag-mtx-1", 0x198e8, prof_hook_11},
  {"sprite__sprite-add-matrix-data", 0x199b0, prof_hook_12},
  {"background__background-upload-vu0", 0x19a18, prof_hook_13},
  {"sky-tng__render-sky-tng", 0x19c18, prof_hook_14},
  {"merc-blend-shape__setup-blerc-chains", 0x19dc6, prof_hook_15},
  {"merc__merc-ctrl__method-id-9", 0x19f80, prof_hook_16},
  {"bones__texscroll-execute", 0x19fd8, prof_hook_17},
  {"ripple__ripple-apply-wave-table", 0x1a068, prof_hook_18},
  {"ripple__ripple-matrix-scale", 0x1a11e, prof_hook_19},
  {"ocean__init-ocean-far-regs", 0x1a1a8, prof_hook_20},
  {"cam-update__update-camera-fog", 0x19bbc, prof_hook_21},
  {"shadow-vu1__shadow-vu1-add-constants", 0x1a274, prof_hook_22},
  {"shadow-cpu__shadow-add-verts", 0x1a32a, prof_hook_23},
  {"shadow-cpu__shadow-add-double-tris", 0x1a41e, prof_hook_24}
};
#define NT ((int)(sizeof(T) / sizeof(T[0])))

volatile uint32_t oj_s7 = 0;
static tai_hook_ref_t refs[25];
static SceUID hids[25];
static volatile uint32_t cnt[25], usec[25];

#define NSTK 8
#define DEPTH 24
typedef struct { uint32_t key; int sp; struct { uint32_t t, lr, idx; } e[DEPTH]; } stk_t;
static stk_t stk[NSTK];

static inline uint32_t tls(void) { uint32_t v; __asm__ volatile("mrc p15,0,%0,c13,c0,3" : "=r"(v)); return v; }
static stk_t *getstk(void) {
  uint32_t k = tls();
  for (int i = 0; i < NSTK; i++) if (stk[i].key == k) return &stk[i];
  for (int i = 0; i < NSTK; i++) if (__sync_bool_compare_and_swap(&stk[i].key, 0, k)) return &stk[i];
  return 0;
}

// devuelve en el par r0:r1 -> r0 = direccion de la funcion original, r1 = 1 si se mide
__attribute__((used, noinline)) uint64_t prof_enter(uint32_t idx, uint32_t lr) {
  struct _tai_hook_user *c = (struct _tai_hook_user *)refs[idx];
  struct _tai_hook_user *n = (struct _tai_hook_user *)c->next;
  uint32_t nx = (uint32_t)(n ? n->func : c->old) | 1u;
  stk_t *s = getstk();
  uint32_t track = 0;
  if (s && s->sp < DEPTH) {
    s->e[s->sp].t = sceKernelGetProcessTimeLow();
    s->e[s->sp].lr = lr;
    s->e[s->sp].idx = idx;
    s->sp++;
    track = 1;
  }
  return (uint64_t)nx | ((uint64_t)track << 32);
}

__attribute__((used, noinline)) uint32_t prof_leave(void) {
  stk_t *s = getstk();
  uint32_t t = sceKernelGetProcessTimeLow();
  s->sp--;
  uint32_t idx = s->e[s->sp].idx;
  cnt[idx]++;
  usec[idx] += t - s->e[s->sp].t;
  return s->e[s->sp].lr;
}

__asm__(".syntax unified\n.thumb\n"".global prof_hook_0\n.thumb_func\n.type prof_hook_0, %function\nprof_hook_0:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#0\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_1\n.thumb_func\n.type prof_hook_1, %function\nprof_hook_1:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#1\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_2\n.thumb_func\n.type prof_hook_2, %function\nprof_hook_2:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#2\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_3\n.thumb_func\n.type prof_hook_3, %function\nprof_hook_3:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#3\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_4\n.thumb_func\n.type prof_hook_4, %function\nprof_hook_4:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#4\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_5\n.thumb_func\n.type prof_hook_5, %function\nprof_hook_5:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#5\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_6\n.thumb_func\n.type prof_hook_6, %function\nprof_hook_6:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#6\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_7\n.thumb_func\n.type prof_hook_7, %function\nprof_hook_7:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#7\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_8\n.thumb_func\n.type prof_hook_8, %function\nprof_hook_8:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#8\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_9\n.thumb_func\n.type prof_hook_9, %function\nprof_hook_9:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#9\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_10\n.thumb_func\n.type prof_hook_10, %function\nprof_hook_10:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#10\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_11\n.thumb_func\n.type prof_hook_11, %function\nprof_hook_11:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#11\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_12\n.thumb_func\n.type prof_hook_12, %function\nprof_hook_12:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#12\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_13\n.thumb_func\n.type prof_hook_13, %function\nprof_hook_13:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#13\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_14\n.thumb_func\n.type prof_hook_14, %function\nprof_hook_14:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#14\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_15\n.thumb_func\n.type prof_hook_15, %function\nprof_hook_15:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#15\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_16\n.thumb_func\n.type prof_hook_16, %function\nprof_hook_16:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#16\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_17\n.thumb_func\n.type prof_hook_17, %function\nprof_hook_17:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#17\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_18\n.thumb_func\n.type prof_hook_18, %function\nprof_hook_18:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#18\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_19\n.thumb_func\n.type prof_hook_19, %function\nprof_hook_19:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#19\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_20\n.thumb_func\n.type prof_hook_20, %function\nprof_hook_20:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#20\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_21\n.thumb_func\n.type prof_hook_21, %function\nprof_hook_21:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#21\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_22\n.thumb_func\n.type prof_hook_22, %function\nprof_hook_22:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#22\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_23\n.thumb_func\n.type prof_hook_23, %function\nprof_hook_23:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#23\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_hook_24\n.thumb_func\n.type prof_hook_24, %function\nprof_hook_24:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nldr r12,=oj_s7\nstr r6,[r12]\nmovs r0,#24\nmov r1,lr\nbl prof_enter\n"
"mov r12,r0\ncmp r1,#0\nvpop {d0-d7}\npop {r0-r3,r4,lr}\nbeq 1f\nldr lr,=prof_exit\n1: bx r12\n.ltorg\n"".global prof_exit\n.thumb_func\n.type prof_exit, %function\nprof_exit:\n"
"push {r0-r3,r4,lr}\nvpush {d0-d7}\nbl prof_leave\nstr r0,[sp,#84]\nvpop {d0-d7}\npop {r0-r3,r4,pc}\n.ltorg\n");

void prof_init(SceUID modid) {
  int ok = 0;
  for (int i = 0; i < NT; i++) hids[i] = -1;
  for (int i = 0; i < NT; i++) {
    hids[i] = taiHookFunctionOffset(&refs[i], modid, 0, T[i].off, 1, (const void *)T[i].hook);
    if (hids[i] >= 0) ok++; else LG("prof: no se pudo enganchar %s (%x)\n", T[i].name, hids[i]);
  }
  LG("prof: %d/%d funciones enganchadas\n", ok, NT);
}

void prof_release(void) {
  for (int i = 0; i < NT; i++) if (hids[i] >= 0) taiHookRelease(hids[i], refs[i]);
}

// escribe las 10 funciones mas costosas de la ventana (por cuadro) y reinicia
void prof_dump(uint32_t frames) {
  if (!frames) return;
  int order[NT];
  for (int i = 0; i < NT; i++) order[i] = i;
  for (int a = 0; a < 10 && a < NT; a++)
    for (int b = a + 1; b < NT; b++)
      if (usec[order[b]] > usec[order[a]]) { int t = order[a]; order[a] = order[b]; order[b] = t; }
  for (int a = 0; a < 10 && a < NT; a++) {
    int i = order[a];
    if (!cnt[i]) break;
    LG("   prof %s: %u llamadas, %u us por cuadro\n", T[i].name, cnt[i] / frames, usec[i] / frames);
  }
  for (int i = 0; i < NT; i++) cnt[i] = usec[i] = 0;
}

// engancha solo una funcion (para capturar s7 sin el costo de medir todo)
int prof_init_one(SceUID modid, const char *name) {
  for (int i = 0; i < NT; i++) hids[i] = -1;
  for (int i = 0; i < NT; i++) {
    if (sceClibStrncmp(T[i].name, name, 64) != 0) continue;
    hids[i] = taiHookFunctionOffset(&refs[i], modid, 0, T[i].off, 1, (const void *)T[i].hook);
    LG("sym: gancho %s -> %x\n", name, hids[i]);
    return hids[i] >= 0 ? 0 : -1;
  }
  return -1;
}
