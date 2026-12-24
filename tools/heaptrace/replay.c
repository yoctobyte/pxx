/* tools/heaptrace/replay.c TRACE -- replays an mtrace.c trace against this
   program's own malloc (crtl's = the pxx heap when pxx builds it; glibc's
   when gcc does) and prints the peak RSS and the time. Every allocated byte
   is written, so RSS counts what the allocator really holds. The pointer
   map lives in its own mmap, outside the heap being measured. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>

#define HBITS 24
#define HSIZE (1UL << HBITS)
typedef struct { uint64_t key; char *p; uint64_t n; } ent;
static ent *tab;

static uint64_t hsh(uint64_t k) { k ^= k >> 33; k *= 0xff51afd7ed558ccdULL; k ^= k >> 33; return k & (HSIZE - 1); }
static ent *find(uint64_t k, int make) {
  uint64_t i = hsh(k);
  for (;;) {
    if (tab[i].key == k) return &tab[i];
    if (tab[i].key == 0) { if (!make) return 0; tab[i].key = k; return &tab[i]; }
    i = (i + 1) & (HSIZE - 1);
  }
}
/* backward-shift delete keeps the probe chains intact */
static void del(ent *e) {
  uint64_t i = (uint64_t)(e - tab), j = i;
  for (;;) {
    j = (j + 1) & (HSIZE - 1);
    if (tab[j].key == 0) break;
    uint64_t h = hsh(tab[j].key);
    if ((j > i && (h <= i || h > j)) || (j < i && (h <= i && h > j))) { tab[i] = tab[j]; i = j; }
  }
  tab[i].key = 0;
}
static long rss_kb(const char *what) {
  FILE *f = fopen("/proc/self/status", "r"); char line[256]; long v = -1;
  if (!f) return -1;
  while (fgets(line, sizeof line, f))
    if (strncmp(line, what, strlen(what)) == 0) { v = atol(line + strlen(what)); break; }
  fclose(f);
  return v;
}
int main(int argc, char **argv) {
  FILE *f; unsigned char r[25]; uint64_t a, b, c, ops = 0, live = 0, peak = 0; long base;
  struct timespec t0, t1;
  if (argc < 2 || !(f = fopen(argv[1], "rb"))) { fprintf(stderr, "usage: replay TRACE\n"); return 2; }
  tab = mmap(0, HSIZE * sizeof(ent), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (tab == MAP_FAILED) return 3;
  base = rss_kb("VmRSS:");
  clock_gettime(CLOCK_MONOTONIC, &t0);
  while (fread(r, 1, 25, f) == 25) {
    memcpy(&a, r + 1, 8); memcpy(&b, r + 9, 8); memcpy(&c, r + 17, 8);
    ops++;
    if (r[0] == 'm' || r[0] == 'c' || r[0] == 'a') {
      char *p = r[0] == 'a' ? aligned_alloc(c < 8 ? 8 : c, (a + c - 1) / c * c) : malloc(a ? a : 1);
      ent *e;
      if (!p) { fprintf(stderr, "out of memory at op %llu\n", (unsigned long long)ops); return 4; }
      memset(p, 1, a);
      e = find(b, 1); e->p = p; e->n = a; live += a;
    } else if (r[0] == 'r') {
      ent *e = a ? find(a, 0) : 0; char *p; uint64_t old = e ? e->n : 0;
      p = realloc(e ? e->p : 0, b ? b : 1);
      if (!p) return 4;
      if (b > old) memset(p + old, 1, b - old);
      live = live - old + b;
      if (e) del(e);
      e = find(c, 1); e->p = p; e->n = b;
    } else if (r[0] == 'f') {
      ent *e = find(a, 0);
      if (e) { free(e->p); live -= e->n; del(e); }
    }
    if (live > peak) peak = live;
  }
  clock_gettime(CLOCK_MONOTONIC, &t1);
  printf("ops %llu  peak live %llu MB  peak RSS %ld MB (table %ld MB)  %.2f s\n",
         (unsigned long long)ops, (unsigned long long)(peak >> 20),
         (rss_kb("VmHWM:") - base) / 1024, base / 1024,
         (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9);
  return 0;
}
