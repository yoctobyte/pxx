/* lib/cxxrt, the setjmp C++ exception runtime, driven the way the C++17
   frontend lowers try/catch/throw and destructors (pxx_cxxrt.h). Each
   scenario is test/cxx/cxxrt_basic.cpp's, lowered by hand; the row compares
   this program's output with g++'s build of that file.
   Covered: catch by value/reference/pointer, a derived class caught as its
   base (the program's own type_info objects, matched by libstdc++'s
   __do_catch), catch (...), rethrow, a throw out of a handler, destructors
   run on unwinding with uncaught_exceptions() == 1, std::string::at's error
   raised inside libstdc++.so and caught here (std::__throw_out_of_range_fmt
   interposed), and std::bad_alloc from operator new. */
#include <stdio.h>
#include "../lib/cxxrt/pxx_cxxrt.c"
#include "c_dynexport/stdc++.h"   /* std::string::at */

/* struct A { int v; };  struct B : A { };  -- and their type_info objects */
struct A { int v; };
static struct { const void *vptr; const char *name; } ti_A;
static struct { const void *vptr; const char *name; const void *base; } ti_B;

static void init_typeinfo(void)
{
  ti_A.vptr = _ZTVN10__cxxabiv117__class_type_infoE + 16;
  ti_A.name = "1A";
  ti_B.vptr = _ZTVN10__cxxabiv120__si_class_type_infoE + 16;
  ti_B.name = "1B";
  ti_B.base = &ti_A;
}

/* struct Noisy { const char *n; ~Noisy(); } */
struct Noisy { const char *n; };
static void Noisy_dtor(void *self)
{
  printf("~%s uncaught=%d\n", ((struct Noisy *)self)->n, pxx_cxx_uncaught_exceptions());
}

static void thrower(int k)
{
  struct Noisy a = { "a" };
  pxx_cxx_cleanup ca;
  struct Noisy b = { "b" };
  pxx_cxx_cleanup cb;
  pxx_cxx_cleanup_push(&ca, Noisy_dtor, &a);
  pxx_cxx_cleanup_push(&cb, Noisy_dtor, &b);
  if (k == 1) {                                     /* throw 42; */
    int *e = pxx_cxx_alloc_exception(sizeof(int));
    *e = 42;
    pxx_cxx_throw(e, _ZTIi, 0);
  }
  if (k == 2) {                                     /* B e; e.v = 7; throw e; */
    struct A *e = pxx_cxx_alloc_exception(sizeof(struct A));
    e->v = 7;
    pxx_cxx_throw(e, &ti_B, 0);
  }
  if (k == 3) {                                     /* throw "text"; */
    const char **e = pxx_cxx_alloc_exception(sizeof(const char *));
    *e = "text";
    pxx_cxx_throw(e, _ZTIPKc, 0);
  }
  pxx_cxx_cleanup_pop(&cb, 1);
  pxx_cxx_cleanup_pop(&ca, 1);
}

int main(void)
{
  void *adj;
  init_typeinfo();

  /* 1: catch (int i) */
  { pxx_cxx_frame f;
    if (setjmp(f.jb) == 0) { pxx_cxx_try_enter(&f); thrower(1); pxx_cxx_try_leave(&f); }
    else if (pxx_cxx_catch_match(_ZTIi, &adj)) {
      pxx_cxx_begin_catch(); printf("1 caught int %d\n", *(int *)adj); pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  /* 2: B thrown, catch (A &a) */
  { pxx_cxx_frame f;
    if (setjmp(f.jb) == 0) { pxx_cxx_try_enter(&f); thrower(2); pxx_cxx_try_leave(&f); }
    else if (pxx_cxx_catch_match(&ti_A, &adj)) {
      pxx_cxx_begin_catch(); printf("2 caught A v=%d\n", ((struct A *)adj)->v); pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  /* 3: catch (int) skipped, catch (const char *s) */
  { pxx_cxx_frame f;
    if (setjmp(f.jb) == 0) { pxx_cxx_try_enter(&f); thrower(3); pxx_cxx_try_leave(&f); }
    else if (pxx_cxx_catch_match(_ZTIi, &adj)) {
      pxx_cxx_begin_catch(); printf("3 wrong\n"); pxx_cxx_end_catch();
    } else if (pxx_cxx_catch_match(_ZTIPKc, &adj)) {
      pxx_cxx_begin_catch(); printf("3 caught const char* %s\n", (const char *)adj); pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  /* 4: no inner handler matches; the outer catch (...) takes it */
  { pxx_cxx_frame fo;
    if (setjmp(fo.jb) == 0) {
      pxx_cxx_try_enter(&fo);
      { pxx_cxx_frame fi;
        if (setjmp(fi.jb) == 0) { pxx_cxx_try_enter(&fi); thrower(1); pxx_cxx_try_leave(&fi); }
        else if (pxx_cxx_catch_match(_ZTIPKc, &adj)) {
          pxx_cxx_begin_catch(); printf("4 wrong\n"); pxx_cxx_end_catch();
        } else pxx_cxx_resume(); }
      pxx_cxx_try_leave(&fo);
    } else if (pxx_cxx_catch_match(0, &adj)) {
      pxx_cxx_begin_catch(); printf("4 outer caught ...\n"); pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  /* 5: catch (B &) { throw; } caught again as A & */
  { pxx_cxx_frame fo;
    if (setjmp(fo.jb) == 0) {
      pxx_cxx_try_enter(&fo);
      { pxx_cxx_frame fi;
        if (setjmp(fi.jb) == 0) { pxx_cxx_try_enter(&fi); thrower(2); pxx_cxx_try_leave(&fi); }
        else if (pxx_cxx_catch_match(&ti_B, &adj)) {
          pxx_cxx_begin_catch(); printf("5 inner, rethrow\n"); pxx_cxx_rethrow();
        } else pxx_cxx_resume(); }
      pxx_cxx_try_leave(&fo);
    } else if (pxx_cxx_catch_match(&ti_A, &adj)) {
      pxx_cxx_begin_catch(); printf("5 outer caught A v=%d\n", ((struct A *)adj)->v); pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  /* 6: std::string s; s.at(5); -- raised inside libstdc++.so */
  { pxx_cxx_frame f;
    if (setjmp(f.jb) == 0) {
      struct pxx_cxx_string s;
      pxx_cxx_try_enter(&f);
      s.p = s.buf; s.n = 0; s.buf[0] = 0;
      _ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE2atEm(&s, 5);
      pxx_cxx_try_leave(&f);
    } else if (pxx_cxx_catch_match(_ZTISt9exception, &adj)) {
      pxx_cxx_begin_catch();
      printf("6 caught: %s\n", ((const char *(*)(void *))(*(void ***)adj)[2])(adj));
      pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  /* 7: catch (std::exception &) { throw 99; } -- the first is destroyed */
  { pxx_cxx_frame fo;
    if (setjmp(fo.jb) == 0) {
      pxx_cxx_try_enter(&fo);
      { pxx_cxx_frame fi;
        if (setjmp(fi.jb) == 0) {
          pxx_cxx_try_enter(&fi);
          _ZSt21__throw_runtime_errorPKc("first");
          pxx_cxx_try_leave(&fi);
        } else if (pxx_cxx_catch_match(_ZTISt9exception, &adj)) {
          int *e;
          pxx_cxx_begin_catch();
          e = pxx_cxx_alloc_exception(sizeof(int));
          *e = 99;
          pxx_cxx_throw(e, _ZTIi, 0);
        } else pxx_cxx_resume(); }
      pxx_cxx_try_leave(&fo);
    } else if (pxx_cxx_catch_match(_ZTIi, &adj)) {
      pxx_cxx_begin_catch(); printf("7 caught replacement %d\n", *(int *)adj); pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  /* 8: operator new failing throws std::bad_alloc */
  { pxx_cxx_frame f;
    if (setjmp(f.jb) == 0) {
      void *p;
      pxx_cxx_try_enter(&f);
      p = _Znwm(~(size_t)0 >> 2);
      printf("8 wrong %p\n", p);
      pxx_cxx_try_leave(&f);
    } else if (pxx_cxx_catch_match(_ZTISt9bad_alloc, &adj)) {
      pxx_cxx_begin_catch();
      printf("8 caught: %s\n", ((const char *(*)(void *))(*(void ***)adj)[2])(adj));
      pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }

  printf("end uncaught=%d\n", pxx_cxx_uncaught_exceptions());
  return 0;
}
