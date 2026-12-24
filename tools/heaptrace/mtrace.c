/* tools/heaptrace/mtrace.c -- LD_PRELOAD shim that records a program's
   malloc/calloc/realloc/free/posix_memalign/aligned_alloc/memalign calls to
   $HEAPTRACE_FILE as 25-byte records (op, a, b, c little-endian 64-bit):
     'm' size ptr 0      'c' size ptr 0      'r' oldptr size newptr
     'f' ptr 0 0         'a' size ptr align
   replay.c replays the file against another allocator. Host side only (built
   with the host compiler; the program traced is a glibc one). */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

static void *(*rmalloc)(size_t), *(*rcalloc)(size_t, size_t), *(*rrealloc)(void *, size_t);
static void (*rfree)(void *);
static int (*rpm)(void **, size_t, size_t);
static int fd = -2, busy;
static unsigned char buf[1 << 20];
static size_t nbuf;
static char boot[1 << 16];
static size_t bootn;

static void flush(void) { if (fd >= 0 && nbuf) { size_t o = 0; while (o < nbuf) { ssize_t w = write(fd, buf + o, nbuf - o); if (w <= 0) break; o += (size_t)w; } } nbuf = 0; }
static void put(char op, uint64_t a, uint64_t b, uint64_t c) {
  if (fd == -2) { const char *f = getenv("HEAPTRACE_FILE"); fd = f ? open(f, O_WRONLY | O_CREAT | O_TRUNC, 0644) : -1; }
  if (fd < 0) return;
  if (nbuf + 25 > sizeof buf) flush();
  buf[nbuf++] = (unsigned char)op;
  memcpy(buf + nbuf, &a, 8); memcpy(buf + nbuf + 8, &b, 8); memcpy(buf + nbuf + 16, &c, 8);
  nbuf += 24;
}
__attribute__((destructor)) static void fin(void) { flush(); }
static void init(void) {
  if (rmalloc) return;
  busy = 1;
  rmalloc = dlsym(RTLD_NEXT, "malloc"); rcalloc = dlsym(RTLD_NEXT, "calloc");
  rrealloc = dlsym(RTLD_NEXT, "realloc"); rfree = dlsym(RTLD_NEXT, "free");
  rpm = dlsym(RTLD_NEXT, "posix_memalign");
  busy = 0;
}
static int isboot(void *p) { return (char *)p >= boot && (char *)p < boot + sizeof boot; }
void *malloc(size_t n) {
  void *p;
  if (busy) { p = boot + bootn; bootn += (n + 15) & ~(size_t)15; return p; }
  init(); p = rmalloc(n); if (!busy) { busy = 1; put('m', n, (uintptr_t)p, 0); busy = 0; } return p;
}
void *calloc(size_t k, size_t n) {
  void *p;
  if (busy || !rcalloc) { p = boot + bootn; bootn += (k * n + 15) & ~(size_t)15; return p; }
  init(); p = rcalloc(k, n); busy = 1; put('c', k * n, (uintptr_t)p, 0); busy = 0; return p;
}
void *realloc(void *o, size_t n) {
  void *p;
  init();
  if (isboot(o)) { p = rmalloc(n); memcpy(p, o, n); busy = 1; put('m', n, (uintptr_t)p, 0); busy = 0; return p; }
  p = rrealloc(o, n); busy = 1; put('r', (uintptr_t)o, n, (uintptr_t)p); busy = 0; return p;
}
void free(void *p) {
  if (!p || isboot(p)) return;
  init(); rfree(p); busy = 1; put('f', (uintptr_t)p, 0, 0); busy = 0;
}
int posix_memalign(void **out, size_t al, size_t n) {
  int r; init(); r = rpm(out, al, n);
  if (!r) { busy = 1; put('a', n, (uintptr_t)*out, al); busy = 0; }
  return r;
}
void *aligned_alloc(size_t al, size_t n) { void *p = 0; return posix_memalign(&p, al < sizeof(void *) ? sizeof(void *) : al, n) ? 0 : p; }
void *memalign(size_t al, size_t n) { return aligned_alloc(al, n); }
void *valloc(size_t n) { return aligned_alloc(4096, n); }
