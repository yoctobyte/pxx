// gcc predefines __linux, __unix and __gnu_linux__ beside __linux__ and
// __unix__, in strict -std=c++17 too. cmake's command-line length limit
// tests `defined(__linux)`; without it the limit was 0, Ninja never got a
// response file and a long link failed with "Argument list too long".
#include <cstdio>
int main()
{
  int n = 0;
#ifdef __linux
  n += 1;
#endif
#ifdef __unix
  n += 2;
#endif
#ifdef __gnu_linux__
  n += 4;
#endif
#if defined(__linux__) && defined(__unix__)
  n += 8;
#endif
  std::printf("%d\n", n);
  return n == 15 ? 0 : 1;
}
