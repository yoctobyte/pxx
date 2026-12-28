/* __builtin_cpu_init, cpu_supports, cpu_is */
#include <stdio.h>
/* what the processor has is not known here: agreement with the asked-for baseline */
int main(void) {
  __builtin_cpu_init();
  printf("%d %d\n", __builtin_cpu_supports("sse2") != 0, __builtin_cpu_supports("cmov") != 0);
  printf("%d\n", !__builtin_cpu_supports("avx2") || __builtin_cpu_supports("avx"));
  printf("%d\n", __builtin_cpu_is("intel") + __builtin_cpu_is("amd") <= 1);
  return 0;
}
