/* lib/cxxrt: libstdc++'s error reports for streams, system calls, futures
   and regular expressions, raised through std::__throw_* (which lib/cxxrt
   defines in the program), caught by their own type, their base and
   std::exception. Lowered by hand as the C++17 frontend lowers try/catch;
   the row compares with g++'s build of test/cxx/cxxrt_throw_more.cpp. */
#include <stdio.h>
#include <errno.h>
#include "../lib/cxxrt/pxx_cxxrt.c"

typedef const char *(*pxx_name_fn)(const void *);

static const char *what(void *e) { return ((const char *(*)(void *))(*(void ***)e)[2])(e); }
/* e.code() of a system_error: the error_code after the runtime_error */
static int code_value(void *e) { return ((struct pxx_cxx_error_code *)((char *)e + 16))->value; }
/* e.code().category().name(): error_category's first virtual after the two destructors */
static const char *code_cat(void *e)
{
  const void *cat = ((struct pxx_cxx_error_code *)((char *)e + 16))->cat;
  return ((pxx_name_fn)(*(void ***)cat)[2])(cat);
}

#define TRY(f) if (setjmp((f).jb) == 0) { pxx_cxx_try_enter(&(f));
#define END_TRY(f) pxx_cxx_try_leave(&(f)); }

int main(void)
{
  void *e;
  int k;
  printf("sizes %d %d %d %d\n", 32, 32, 32, 24);

  { pxx_cxx_frame f;
    TRY(f) _ZSt19__throw_ios_failurePKc("stream gone"); END_TRY(f)
    else if (pxx_cxx_catch_match(_ZTINSt8ios_base7failureB5cxx11E, &e)) {
      pxx_cxx_begin_catch();
      printf("ios1: %s | %d %s\n", what(e), code_value(e), code_cat(e));
      pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  { pxx_cxx_frame f;
    TRY(f) _ZSt19__throw_ios_failurePKci("stream gone", EBADF); END_TRY(f)
    else if (pxx_cxx_catch_match(_ZTISt12system_error, &e)) {
      pxx_cxx_begin_catch();
      printf("ios2: %s | %d %s\n", what(e), code_value(e), code_cat(e));
      pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  { pxx_cxx_frame f;
    TRY(f) _ZSt20__throw_system_errori(EAGAIN); END_TRY(f)
    else if (pxx_cxx_catch_match(_ZTISt12system_error, &e)) {
      pxx_cxx_begin_catch();
      printf("sys: %s | %d %s\n", what(e), code_value(e), code_cat(e));
      pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  for (k = 1; k <= 4; k++) {
    pxx_cxx_frame f;
    TRY(f) _ZSt20__throw_future_errori(k); END_TRY(f)
    else if (pxx_cxx_catch_match(_ZTISt11logic_error, &e)) {
      pxx_cxx_begin_catch(); printf("fut%d: %s\n", k, what(e)); pxx_cxx_end_catch();
    } else pxx_cxx_resume();
  }

  { pxx_cxx_frame f;
    TRY(f) _ZSt20__throw_future_errori(4); END_TRY(f)
    else if (pxx_cxx_catch_match(_ZTISt12future_error, &e)) {
      pxx_cxx_begin_catch();
      printf("futcode: %d %s\n", code_value(e), code_cat(e));
      pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  { pxx_cxx_frame f;
    TRY(f) _ZSt19__throw_regex_errorNSt15regex_constants10error_typeE(4); END_TRY(f)
    else if (pxx_cxx_catch_match(_ZTISt11regex_error, &e)) {
      pxx_cxx_begin_catch();
      printf("re: %s | %d\n", what(e), *(int *)((char *)e + 16));
      pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  { pxx_cxx_frame f;
    TRY(f) _ZSt19__throw_regex_errorNSt15regex_constants10error_typeE(5); END_TRY(f)
    else if (pxx_cxx_catch_match(_ZTISt9exception, &e)) {
      pxx_cxx_begin_catch(); printf("re2: %s\n", what(e)); pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }
  return 0;
}
