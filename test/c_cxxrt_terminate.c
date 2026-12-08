/* lib/cxxrt: every way a C++ program ends in std::terminate, lowered by hand
   as the C++17 frontend lowers it (pxx_cxxrt.h), one per argument. The row
   compares stderr and the exit status with g++'s build of
   test/cxx/cxxrt_terminate.cpp: libstdc++'s verbose-terminate text, then
   abort (134). */
#include <stdio.h>
#include <stdlib.h>
#include "../lib/cxxrt/pxx_cxxrt.c"

/* static void f_noexcept() noexcept { throw 42; } */
static void f_noexcept(void)
{
  pxx_cxx_frame f;
  if (setjmp(f.jb) == 0) {
    int *e;
    pxx_cxx_try_enter(&f);
    e = pxx_cxx_alloc_exception(sizeof(int));
    *e = 42;
    pxx_cxx_throw(e, _ZTIi, 0);
    pxx_cxx_try_leave(&f);
  } else pxx_cxx_noexcept_violation();
}

int main(int argc, char **argv)
{
  int k = argc > 1 ? atoi(argv[1]) : 0;
  void *adj;
  setvbuf(stdout, NULL, _IONBF, 0);
  printf("start %d\n", k);
  if (k == 1) f_noexcept();
  if (k == 2) _ZSt21__throw_runtime_errorPKc("boom");
  if (k == 3) {
    pxx_cxx_frame f;
    if (setjmp(f.jb) == 0) {
      pxx_cxx_try_enter(&f);
      _ZSt21__throw_runtime_errorPKc("x");
      pxx_cxx_try_leave(&f);
    } else if (pxx_cxx_catch_match(_ZTISt9exception, &adj)) {
      pxx_cxx_begin_catch();
      _ZSt9terminatev();
    } else pxx_cxx_resume();
  }
  if (k == 4) _ZSt9terminatev();
  if (k == 5) {
    pxx_cxx_frame f;
    if (setjmp(f.jb) == 0) {
      pxx_cxx_try_enter(&f);
      pxx_cxx_rethrow();
      pxx_cxx_try_leave(&f);
    } else if (pxx_cxx_catch_match(0, &adj)) {
      pxx_cxx_begin_catch(); printf("wrong\n"); pxx_cxx_end_catch();
    } else pxx_cxx_resume();
  }
  printf("end\n");
  return 0;
}
