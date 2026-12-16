// El SDK nuevo genera llamadas a memcpy/memset/memmove aunque se enlace con -nostdlib.
#include <vitasdk.h>
void *memcpy(void *d, const void *s, unsigned int n) { return sceClibMemcpy(d, s, n); }
void *memset(void *d, int c, unsigned int n) { return sceClibMemset(d, c, n); }
void *memmove(void *d, const void *s, unsigned int n) { return sceClibMemmove(d, s, n); }
