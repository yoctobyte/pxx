/* __builtin___clear_cache after writing code */
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
/* write code, clear the cache, run it, change it, run it again */
#if defined(__x86_64__) || defined(__i386__)
static const unsigned char k[2][6] = {{0xb8, 7, 0, 0, 0, 0xc3}, {0xb8, 9, 0, 0, 0, 0xc3}};
#elif defined(__aarch64__)
static const unsigned k[2][2] = {{0x528000e0, 0xd65f03c0}, {0x52800120, 0xd65f03c0}};
#elif defined(__arm__)
static const unsigned k[2][2] = {{0xe3a00007, 0xe12fff1e}, {0xe3a00009, 0xe12fff1e}};
#elif defined(__riscv)
static const unsigned k[2][2] = {{0x00700513, 0x00008067}, {0x00900513, 0x00008067}};
#endif
int main(void) {
  char *p = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  int i, s = 0; int (*f)(void) = (int (*)(void))p;
  if (p == MAP_FAILED) { puts("map"); return 1; }
  for (i = 0; i < 6; i++) { memcpy(p, k[i & 1], sizeof k[0]); __builtin___clear_cache(p, p + sizeof k[0]); s = s * 10 + f(); }
  printf("%d\n", s);
  return 0;
}
