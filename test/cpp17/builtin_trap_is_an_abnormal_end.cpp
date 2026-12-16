// __builtin_trap was undeclared in the C stage (llvm CrashRecoveryTest).
// It never returns; here it is only reached through a value the program
// never has, plus __has_builtin must report it.
#include <cstdio>
static int check(int v)
{
  if (v == 12345) __builtin_trap();
  return v + 1;
}
int main(int argc, char **)
{
#if defined(__has_builtin)
#if __has_builtin(__builtin_trap)
  int has = 1;
#else
  int has = 0;
#endif
#else
  int has = 1;
#endif
  std::printf("%d %d\n", has, check(argc));
  return 0;
}
