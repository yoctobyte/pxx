/* lib/cxxrt: std::exception_ptr and the Itanium __cxa_ throw entry points,
   lowered by hand from test/cxx/cxxrt_exception_ptr.cpp as the C++17
   frontend lowers it (pxx_cxxrt.h); the row compares with g++'s build.
   Shows the object living exactly as long as g++ keeps it: past its handler
   while an exception_ptr holds it, gone with the last reference. */
#include <stdio.h>
#include "../lib/cxxrt/pxx_cxxrt.c"

/* struct Counted { int v; ~Counted(); } and its type_info */
struct Counted { int v; };
static struct { const void *vptr; const char *name; } ti_Counted;
static void Counted_dtor(void *self) { printf("~Counted %d\n", ((struct Counted *)self)->v); }

typedef void *exception_ptr;             /* { void *_M_exception_object; } */

static const char *what(void *e) { return ((const char *(*)(void *))(*(void ***)e)[2])(e); }

int main(void)
{
  exception_ptr p = 0;
  void *adj;
  ti_Counted.vptr = _ZTVN10__cxxabiv117__class_type_infoE + 16;
  ti_Counted.name = "7Counted";

  printf("empty %d\n", p != 0);
  { pxx_cxx_frame f;                    /* try { throw runtime_error("kept"); } */
    if (setjmp(f.jb) == 0) {
      pxx_cxx_try_enter(&f);
      _ZSt21__throw_runtime_errorPKc("kept");
      pxx_cxx_try_leave(&f);
    } else if (pxx_cxx_catch_match(0, &adj)) {   /* catch (...) { p = current_exception(); } */
      exception_ptr t;
      pxx_cxx_begin_catch();
      _ZSt17current_exceptionv(&t);
      _ZNSt15__exception_ptr13exception_ptraSERKS0_(&p, &t);
      _ZNSt15__exception_ptr13exception_ptrD1Ev(&t);
      pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }
  printf("held %d\n", p != 0);
  {
    exception_ptr q, null = 0;
    _ZNSt15__exception_ptr13exception_ptrC1ERKS0_(&q, &p);
    _ZNSt15__exception_ptr13exception_ptraSERKS0_(&p, &null);
    printf("moved %d %d\n", p != 0, q != 0);
    { pxx_cxx_frame f;
      if (setjmp(f.jb) == 0) {
        pxx_cxx_try_enter(&f);
        _ZSt17rethrow_exceptionNSt15__exception_ptr13exception_ptrE(&q);
        pxx_cxx_try_leave(&f);
      } else if (pxx_cxx_catch_match(_ZTISt9exception, &adj)) {
        pxx_cxx_begin_catch(); printf("rethrown: %s\n", what(adj)); pxx_cxx_end_catch();
      } else pxx_cxx_resume(); }
    { pxx_cxx_frame f;
      if (setjmp(f.jb) == 0) {
        pxx_cxx_try_enter(&f);
        _ZSt17rethrow_exceptionNSt15__exception_ptr13exception_ptrE(&q);
        pxx_cxx_try_leave(&f);
      } else if (pxx_cxx_catch_match(_ZTISt13runtime_error, &adj)) {
        pxx_cxx_begin_catch(); printf("again: %s\n", what(adj)); pxx_cxx_end_catch();
      } else pxx_cxx_resume(); }
    _ZNSt15__exception_ptr13exception_ptrD1Ev(&q);
  }
  printf("released\n");
  {
    /* exception_ptr c = make_exception_ptr(Counted{7}); -- the template's body */
    exception_ptr c;
    struct Counted tmp = { 7 };
    struct Counted *e = __cxa_allocate_exception(sizeof(struct Counted));
    __cxa_init_primary_exception(e, &ti_Counted, Counted_dtor);
    *e = tmp;
    _ZNSt15__exception_ptr13exception_ptrC1EPv(&c, e);
    Counted_dtor(&tmp);                 /* the argument, at the end of the full expression */
    printf("made\n");
    { pxx_cxx_frame f;
      if (setjmp(f.jb) == 0) {
        pxx_cxx_try_enter(&f);
        _ZSt17rethrow_exceptionNSt15__exception_ptr13exception_ptrE(&c);
        pxx_cxx_try_leave(&f);
      } else if (pxx_cxx_catch_match(&ti_Counted, &adj)) {
        pxx_cxx_begin_catch(); printf("caught Counted %d\n", ((struct Counted *)adj)->v); pxx_cxx_end_catch();
      } else pxx_cxx_resume(); }
    printf("handler done\n");
    _ZNSt15__exception_ptr13exception_ptrD1Ev(&c);
  }
  printf("ptr gone\n");
  { pxx_cxx_frame f;                    /* throw std::logic_error("direct"); as compiled code throws */
    if (setjmp(f.jb) == 0) {
      void *obj;
      pxx_cxx_try_enter(&f);
      obj = __cxa_allocate_exception(16);
      _ZNSt11logic_errorC1EPKc(obj, "direct");
      __cxa_throw(obj, _ZTISt11logic_error, _ZNSt11logic_errorD1Ev);
      pxx_cxx_try_leave(&f);
    } else if (pxx_cxx_catch_match(_ZTISt11logic_error, &adj)) {
      pxx_cxx_begin_catch(); printf("direct: %s\n", what(adj)); pxx_cxx_end_catch();
    } else pxx_cxx_resume(); }
  { exception_ptr t;
    _ZSt17current_exceptionv(&t);
    printf("none %d\n", t != 0);
    _ZNSt15__exception_ptr13exception_ptrD1Ev(&t); }
  return 0;
}
