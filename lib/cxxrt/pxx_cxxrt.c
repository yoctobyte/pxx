/* SPDX-License-Identifier: Zlib */
/* lib/cxxrt: C++ exceptions for pxx on setjmp/longjmp. See pxx_cxxrt.h for
   the lowering the C++17 frontend emits against this.

   Compiled INTO the program (the emitter includes this file), not as part of
   crtl, and that is deliberate: its std::__throw_* and operator new/delete
   definitions must be the PROGRAM's, so the executable exports them and
   libstdc++.so.6 binds to them (bug-c-a-dynamic-executable-does-not-export-
   what-its-shared-libraries-reference). crtl's own bodies are never exported.

   Written from the Itanium C++ ABI (type_info layout and vtable slots) and
   the behaviour of g++ 15 / libstdc++ 15 measured on this host, not from
   their sources. */
#ifdef PXX_CXXRT_FREESTANDING
/* see pxx_cxxrt.h: the libc names used, and nothing else */
void *malloc(size_t);
void free(void *);
void abort(void) __attribute__((noreturn));
int dprintf(int, const char *, ...);
int snprintf(char *, size_t, const char *, ...);
char *strerror(int);
#else
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>
#include <string.h>
#endif
#include "pxx_cxxrt.h"
#include "stdc++.h"

/* ---- type_info, by the Itanium ABI -------------------------------------
   An std::type_info object is { vptr, const char *name }. Its vtable slots
   (after the address point): 0 complete dtor, 1 deleting dtor,
   2 __is_pointer_p, 3 __is_function_p, 4 __do_catch, 5 __do_upcast. */
typedef int (*pxx_ti_is_pointer_fn)(const void *self);
typedef int (*pxx_ti_do_catch_fn)(const void *self, const void *thrown_type,
                                  void **thrown_obj, unsigned outer);
typedef const char *(*pxx_what_fn)(const void *self);

static int pxx_ti_is_pointer(const void *ti)
{
  void **vptr = *(void ***)ti;
  return ((pxx_ti_is_pointer_fn)vptr[2])(ti);
}

static int pxx_ti_do_catch(const void *catch_ti, const void *thrown_ti, void **obj)
{
  void **vptr = *(void ***)catch_ti;
  return ((pxx_ti_do_catch_fn)vptr[4])(catch_ti, thrown_ti, obj, 1);
}

static const char *pxx_ti_name(const void *ti)
{
  const char *n = ((const char *const *)ti)[1];
  if (n && *n == '*') n++;          /* a local type's name is marked '*' */
  return n;
}

/* ---- the exception record ----------------------------------------------
   Sits in front of the thrown object, one allocation, 16-aligned object. */
typedef struct pxx_cxx_rec {
  const void *type_info;
  void (*dtor)(void *);
  int handlers;                     /* handlers currently handling it */
  int rethrown;
  int refs;                         /* std::exception_ptr references */
} pxx_cxx_rec;

#define PXX_CXX_REC_SIZE ((sizeof(pxx_cxx_rec) + 15) & ~(size_t)15)
#define PXX_REC_OF(obj) ((pxx_cxx_rec *)((char *)(obj) - PXX_CXX_REC_SIZE))
#define PXX_OBJ_OF(rec) ((void *)((char *)(rec) + PXX_CXX_REC_SIZE))

/* ---- per-thread state --------------------------------------------------- */
struct pxx_cxx_state {
  pxx_cxx_frame *top;          /* innermost active try */
  pxx_cxx_cleanup *cleanups;   /* innermost registered destructor */
  pxx_cxx_rec *propagating;    /* thrown, not yet caught */
  pxx_cxx_rec *caught;         /* being handled: the innermost handler's */
  /* every running handler, innermost last, with the frame stack while it
     runs. One exception can be in several at once: a function a handler
     calls may rethrow it into a try of its own (`try { throw; } catch`, a
     Lippincott function). Linked through the exception record, that
     second catch made the record its own successor, and the next throw
     walked the cycle forever (nlohmann json's allocator test, rethrows
     inside std::map's copy) */
  struct pxx_cxx_handling { pxx_cxx_rec *rec; pxx_cxx_frame *handler_top; } *hs, hs0[32];
  int hn, hcap;
  int uncaught;
  int in_cleanup;              /* a destructor is running during unwinding */
  pxx_cxx_frame *cleanup_top;  /* the frame that unwinding is headed for:
                                  a throw that would reach it (or beyond)
                                  leaves the running destructor */
};
/* one state for the program: every object a C++ unit compiles into
   carries this runtime (self-contained objects, the default), and its
   weak definitions fold into one copy at link time. A static state was
   one per object, so a throw in one object never reached a catch in
   another (fmt's format_error from format.cc into the user's unit) */
#define pxx_cxx_st __pxx_cxx_st
__attribute__((weak)) _Thread_local struct pxx_cxx_state __pxx_cxx_st;

static void pxx_cxx_destroy(pxx_cxx_rec *r)
{
  if (r->dtor) r->dtor(PXX_OBJ_OF(r));
  free(r);
}

/* An exception lives while a handler handles it, an exception_ptr refers to
   it, or it is on its way to a handler. */
static void pxx_cxx_maybe_destroy(pxx_cxx_rec *r)
{
  if (r->handlers == 0 && r->refs == 0 && pxx_cxx_st.propagating != r) pxx_cxx_destroy(r);
}

__attribute__((weak)) void *pxx_cxx_alloc_exception(size_t size)
{
  pxx_cxx_rec *r = malloc(PXX_CXX_REC_SIZE + size);
  if (!r) {
    dprintf(2, "terminate called: out of memory allocating an exception\n");
    abort();
  }
  r->type_info = 0; r->dtor = 0;
  r->handlers = 0; r->rethrown = 0; r->refs = 0;
  return PXX_OBJ_OF(r);
}

__attribute__((weak)) void pxx_cxx_free_exception(void *obj)
{
  free(PXX_REC_OF(obj));
}

/* "terminate called after throwing an instance of 'T'" and, for an
   std::exception, its what() -- libstdc++'s verbose terminate handler's
   text, measured. */
static void pxx_cxx_terminate_with(pxx_cxx_rec *r) __attribute__((noreturn));
static void pxx_cxx_terminate_with(pxx_cxx_rec *r)
{
  const char *name = pxx_ti_name(r->type_info);
  int status = -1;
  char *dem = __cxa_demangle(name, 0, 0, &status);
  void *obj = PXX_OBJ_OF(r);
  void *base = obj;
  dprintf(2, "terminate called after throwing an instance of '%s'\n",
          status == 0 && dem ? dem : name);
  if (!pxx_ti_is_pointer(r->type_info) &&
      pxx_ti_do_catch(_ZTISt9exception, r->type_info, &base)) {
    const char *w = ((pxx_what_fn)(*(void ***)base)[2])(base);
    dprintf(2, "  what():  %s\n", w);
  }
  abort();
}

__attribute__((weak)) void pxx_cxx_terminate(void)
{
  if (pxx_cxx_st.caught) pxx_cxx_terminate_with(pxx_cxx_st.caught);
  dprintf(2, "terminate called without an active exception\n");
  abort();
}

/* A throw reached the frame around a noexcept function's body. */
__attribute__((weak)) void pxx_cxx_noexcept_violation(void)
{
  if (pxx_cxx_st.propagating) pxx_cxx_terminate_with(pxx_cxx_st.propagating);
  pxx_cxx_terminate();
}

/* std::terminate(): ours, so the library's own calls and the program's report
   the exception THIS runtime is handling (libstdc++'s handler reads its own
   globals, which this runtime never touches, and would say "without an
   active exception"). */
__attribute__((weak)) void _ZSt9terminatev(void) { pxx_cxx_terminate(); }

/* Run the destructors registered since f began, finish the handlers that the
   jump abandons, pop to f's parent and jump to f. */
static void pxx_cxx_propagate(pxx_cxx_rec *r) __attribute__((noreturn));
static void pxx_cxx_propagate(pxx_cxx_rec *r)
{
  pxx_cxx_frame *f = pxx_cxx_st.top;
  pxx_cxx_st.propagating = r;
  if (!f || f->guard) pxx_cxx_terminate_with(r);
  /* a destructor that throws while the stack unwinds for another exception:
     terminate when nothing inside the destructor catches it, so when the
     nearest try is still the one unwinding was headed for. One the
     destructor catches itself is fine (fmt's iterator_buffer flushes in
     its destructor under try/catch (...)) */
  if (pxx_cxx_st.in_cleanup && f == pxx_cxx_st.cleanup_top) pxx_cxx_terminate_with(r);
  while (pxx_cxx_st.cleanups != f->cleanup_mark) {
    pxx_cxx_cleanup *c = pxx_cxx_st.cleanups;
    pxx_cxx_frame *saved_top = pxx_cxx_st.cleanup_top;
    pxx_cxx_st.cleanups = c->prev;
    pxx_cxx_st.in_cleanup++;
    pxx_cxx_st.cleanup_top = f;
    c->fn(c->obj);
    pxx_cxx_st.cleanup_top = saved_top;
    pxx_cxx_st.in_cleanup--;
    pxx_cxx_st.propagating = r;   /* one caught inside the destructor ended */
  }
  /* A handler running with the frame stack at f (or deeper) is abandoned by
     this jump: its catch clause ends here, as if it had reached its end --
     except that the exception it rethrew is the one now propagating. */
  while (pxx_cxx_st.hn > 0) {
    pxx_cxx_rec *h = pxx_cxx_st.hs[pxx_cxx_st.hn - 1].rec;
    pxx_cxx_frame *ht = pxx_cxx_st.hs[pxx_cxx_st.hn - 1].handler_top;
    pxx_cxx_frame *g = pxx_cxx_st.top;
    int abandoned = 0;
    while (g) {
      if (g == ht) { abandoned = 1; break; }
      if (g == f) break;
      g = g->prev;
    }
    if (!abandoned && ht != f) break;
    pxx_cxx_st.hn--;
    pxx_cxx_st.caught = pxx_cxx_st.hn > 0 ? pxx_cxx_st.hs[pxx_cxx_st.hn - 1].rec : 0;
    h->handlers--;
    pxx_cxx_maybe_destroy(h);           /* never r: it is propagating */
  }
  pxx_cxx_st.top = f->prev;
  longjmp(f->jb, 1);
}

__attribute__((weak)) void pxx_cxx_throw(void *obj, const void *type_info, void (*dtor)(void *))
{
  pxx_cxx_rec *r = PXX_REC_OF(obj);
  r->type_info = type_info;
  r->dtor = dtor;
  r->handlers = 0;
  r->rethrown = 0;
  pxx_cxx_st.uncaught++;
  pxx_cxx_propagate(r);
}

__attribute__((weak)) void pxx_cxx_rethrow(void)
{
  pxx_cxx_rec *r = pxx_cxx_st.caught;
  if (!r) pxx_cxx_terminate();
  r->rethrown = 1;
  pxx_cxx_st.uncaught++;
  pxx_cxx_propagate(r);
}

__attribute__((weak)) void pxx_cxx_resume(void)
{
  pxx_cxx_propagate(pxx_cxx_st.propagating);
}

__attribute__((weak)) void pxx_cxx_try_enter(pxx_cxx_frame *f)
{
  f->prev = pxx_cxx_st.top;
  f->cleanup_mark = pxx_cxx_st.cleanups;
  f->guard = 0;
  pxx_cxx_st.top = f;
}

__attribute__((weak)) void pxx_cxx_noexcept_enter(pxx_cxx_frame *f)
{
  f->prev = pxx_cxx_st.top;
  f->cleanup_mark = pxx_cxx_st.cleanups;
  f->guard = 1;
  pxx_cxx_st.top = f;
}

__attribute__((weak)) void pxx_cxx_try_leave(pxx_cxx_frame *f)
{
  pxx_cxx_st.top = f->prev;
}

/* Does the handler for catch_type_info (0: catch (...)) take the
   propagating exception? *adjusted is what the handler binds: the object's
   address adjusted to the caught base for a class, the pointer value itself
   for a pointer -- as g++'s __cxa_begin_catch returns it. */
__attribute__((weak)) int pxx_cxx_catch_match(const void *catch_type_info, void **adjusted)
{
  pxx_cxx_rec *r = pxx_cxx_st.propagating;
  void *p;
  if (!r) return 0;
  p = PXX_OBJ_OF(r);
  if (pxx_ti_is_pointer(r->type_info)) p = *(void **)p;
  if (!catch_type_info) { *adjusted = p; return 1; }
  if (pxx_ti_do_catch(catch_type_info, r->type_info, &p)) { *adjusted = p; return 1; }
  return 0;
}

__attribute__((weak)) void pxx_cxx_begin_catch(void)
{
  pxx_cxx_rec *r = pxx_cxx_st.propagating;
  pxx_cxx_st.propagating = 0;
  pxx_cxx_st.uncaught--;
  r->handlers++;
  r->rethrown = 0;
  if (!pxx_cxx_st.hs) { pxx_cxx_st.hs = pxx_cxx_st.hs0; pxx_cxx_st.hcap = 32; }
  if (pxx_cxx_st.hn == pxx_cxx_st.hcap) {
    struct pxx_cxx_handling *n = malloc(sizeof *n * (size_t)pxx_cxx_st.hcap * 2);
    if (!n) {
      dprintf(2, "terminate called: out of memory for nested exception handlers\n");
      abort();
    }
    for (int i = 0; i < pxx_cxx_st.hn; i++) n[i] = pxx_cxx_st.hs[i];
    if (pxx_cxx_st.hs != pxx_cxx_st.hs0) free(pxx_cxx_st.hs);
    pxx_cxx_st.hs = n; pxx_cxx_st.hcap *= 2;
  }
  pxx_cxx_st.hs[pxx_cxx_st.hn].rec = r;
  pxx_cxx_st.hs[pxx_cxx_st.hn].handler_top = pxx_cxx_st.top;
  pxx_cxx_st.hn++;
  pxx_cxx_st.caught = r;
}

__attribute__((weak)) void pxx_cxx_end_catch(void)
{
  pxx_cxx_rec *r = pxx_cxx_st.caught;
  if (!r || pxx_cxx_st.hn == 0) return;
  pxx_cxx_st.hn--;
  pxx_cxx_st.caught = pxx_cxx_st.hn > 0 ? pxx_cxx_st.hs[pxx_cxx_st.hn - 1].rec : 0;
  r->handlers--;
  pxx_cxx_maybe_destroy(r);
}

__attribute__((weak)) void pxx_cxx_cleanup_push(pxx_cxx_cleanup *c, void (*fn)(void *), void *obj)
{
  c->fn = fn;
  c->obj = obj;
  c->prev = pxx_cxx_st.cleanups;
  pxx_cxx_st.cleanups = c;
}

__attribute__((weak)) void pxx_cxx_cleanup_pop(pxx_cxx_cleanup *c, int run)
{
  pxx_cxx_st.cleanups = c->prev;
  if (run) c->fn(c->obj);
}

__attribute__((weak)) void pxx_cxx_cleanup_drop(pxx_cxx_cleanup *c)
{
  pxx_cxx_cleanup **pp = &pxx_cxx_st.cleanups;
  while (*pp && *pp != c) pp = &(*pp)->prev;
  if (*pp) *pp = c->prev;
}

__attribute__((weak)) void *pxx_cxx_current_exception(void)
{
  return pxx_cxx_st.caught ? PXX_OBJ_OF(pxx_cxx_st.caught) : 0;
}

__attribute__((weak)) int pxx_cxx_uncaught_exceptions(void)
{
  return pxx_cxx_st.uncaught;
}

void _ZSt28__throw_bad_array_new_lengthv(void);

/* ---- std::exception_ptr ------------------------------------------------
   An exception_ptr is one pointer, _M_exception_object; here it points at
   this runtime's thrown object, and its references are counted in the record.
   These are libstdc++'s out-of-line members and the std:: functions, defined
   in the program so the library and the program both use ours; the header's
   inline copy/destroy call _M_addref/_M_release. A class with a non-trivial
   copy constructor is returned through a hidden pointer and passed by
   reference (Itanium C++ ABI), hence the `void **` below. */
__attribute__((weak)) void _ZNSt15__exception_ptr13exception_ptr9_M_addrefEv(void **self)
{
  if (*self) PXX_REC_OF(*self)->refs++;
}
__attribute__((weak)) void _ZNSt15__exception_ptr13exception_ptr10_M_releaseEv(void **self)
{
  if (*self) {
    pxx_cxx_rec *r = PXX_REC_OF(*self);
    r->refs--;
    pxx_cxx_maybe_destroy(r);
  }
}
__attribute__((weak)) void _ZNSt15__exception_ptr13exception_ptrC1EPv(void **self, void *obj)
{
  *self = obj;
  _ZNSt15__exception_ptr13exception_ptr9_M_addrefEv(self);
}
__attribute__((weak)) void _ZNSt15__exception_ptr13exception_ptrC1ERKS0_(void **self, void *const *other)
{
  *self = *other;
  _ZNSt15__exception_ptr13exception_ptr9_M_addrefEv(self);
}
__attribute__((weak)) void _ZNSt15__exception_ptr13exception_ptrC2ERKS0_(void **self, void *const *other)
{
  _ZNSt15__exception_ptr13exception_ptrC1ERKS0_(self, other);
}
__attribute__((weak)) void _ZNSt15__exception_ptr13exception_ptrD1Ev(void **self)
{
  _ZNSt15__exception_ptr13exception_ptr10_M_releaseEv(self);
  *self = 0;
}
__attribute__((weak)) void _ZNSt15__exception_ptr13exception_ptrD2Ev(void **self)
{
  _ZNSt15__exception_ptr13exception_ptrD1Ev(self);
}
__attribute__((weak)) void **_ZNSt15__exception_ptr13exception_ptraSERKS0_(void **self, void *const *other)
{
  void *old = *self;
  *self = *other;
  _ZNSt15__exception_ptr13exception_ptr9_M_addrefEv(self);
  if (old) {
    void *tmp = old;
    _ZNSt15__exception_ptr13exception_ptr10_M_releaseEv(&tmp);
  }
  return self;
}
__attribute__((weak)) const void *_ZNKSt15__exception_ptr13exception_ptr20__cxa_exception_typeEv(void *const *self)
{
  return *self ? PXX_REC_OF(*self)->type_info : 0;
}

/* std::current_exception(): the exception the innermost handler handles */
__attribute__((weak)) void **_ZSt17current_exceptionv(void **ret)
{
  *ret = pxx_cxx_st.caught ? PXX_OBJ_OF(pxx_cxx_st.caught) : 0;
  _ZNSt15__exception_ptr13exception_ptr9_M_addrefEv(ret);
  return ret;
}

/* std::rethrow_exception(exception_ptr): throw the same object again */
__attribute__((weak)) void _ZSt17rethrow_exceptionNSt15__exception_ptr13exception_ptrE(void *const *p)
{
  pxx_cxx_rec *r;
  if (!*p) pxx_cxx_terminate();
  r = PXX_REC_OF(*p);
  pxx_cxx_st.uncaught++;
  pxx_cxx_propagate(r);
}

/* ---- the Itanium __cxa_ entry points -------------------------------------
   What a `throw` compiles to: libstdc++'s own code throws this way (where it
   does not call a std::__throw_* function, e.g. filesystem_error), and so
   does std::make_exception_ptr. Ours, so those throws reach this runtime's
   handlers. A try/catch INSIDE the library is not entered (its handlers are
   found by the unwinder, which a longjmp bypasses) -- the accepted cost. */
__attribute__((weak)) void *__cxa_allocate_exception(size_t size) { return pxx_cxx_alloc_exception(size); }
__attribute__((weak)) void __cxa_free_exception(void *obj) { pxx_cxx_free_exception(obj); }
__attribute__((weak)) void *__cxa_init_primary_exception(void *obj, const void *type_info, void (*dtor)(void *))
{
  pxx_cxx_rec *r = PXX_REC_OF(obj);
  r->type_info = type_info;
  r->dtor = dtor;
  return r;
}
__attribute__((weak)) void __cxa_throw(void *obj, const void *type_info, void (*dtor)(void *))
{
  pxx_cxx_throw(obj, type_info, dtor);
}
__attribute__((weak)) void __cxa_rethrow(void) { pxx_cxx_rethrow(); }
__attribute__((weak)) const void *__cxa_current_exception_type(void)
{
  return pxx_cxx_st.caught ? pxx_cxx_st.caught->type_info : 0;
}
__attribute__((weak)) void __cxa_throw_bad_array_new_length(void) { _ZSt28__throw_bad_array_new_lengthv(); }

/* ---- libstdc++'s error reports, as throws of this runtime ---------------
   The library raises std::out_of_range & co. through these; defined here,
   the executable exports them and the library calls ours. */
static void pxx_cxx_throw_msg(void (*ctor)(void *, const char *), const void *ti,
                              void (*dtor)(void *), const char *msg) __attribute__((noreturn));
static void pxx_cxx_throw_msg(void (*ctor)(void *, const char *), const void *ti,
                              void (*dtor)(void *), const char *msg)
{
  void *obj = pxx_cxx_alloc_exception(16);   /* { vptr, __cow_string } */
  ctor(obj, msg);
  pxx_cxx_throw(obj, ti, dtor);
}

/* a class whose only state is its vptr (bad_alloc, bad_cast, ...): the
   object is the vtable's address point, 16 bytes in */
static void pxx_cxx_throw_vptr(void **vtable, const void *ti, void (*dtor)(void *))
  __attribute__((noreturn));
static void pxx_cxx_throw_vptr(void **vtable, const void *ti, void (*dtor)(void *))
{
  void *obj = pxx_cxx_alloc_exception(sizeof(void *));
  *(const void **)obj = &vtable[2];
  pxx_cxx_throw(obj, ti, dtor);
}

__attribute__((weak)) void _ZSt17__throw_bad_allocv(void)
{ pxx_cxx_throw_vptr(_ZTVSt9bad_alloc, _ZTISt9bad_alloc, _ZNSt9bad_allocD1Ev); }
__attribute__((weak)) void _ZSt28__throw_bad_array_new_lengthv(void)
{ pxx_cxx_throw_vptr(_ZTVSt20bad_array_new_length, _ZTISt20bad_array_new_length,
                     _ZNSt20bad_array_new_lengthD1Ev); }
__attribute__((weak)) void _ZSt16__throw_bad_castv(void)
{ pxx_cxx_throw_vptr(_ZTVSt8bad_cast, _ZTISt8bad_cast, _ZNSt8bad_castD1Ev); }
__attribute__((weak)) void _ZSt18__throw_bad_typeidv(void)
{ pxx_cxx_throw_vptr(_ZTVSt10bad_typeid, _ZTISt10bad_typeid, _ZNSt10bad_typeidD1Ev); }
__attribute__((weak)) void _ZSt25__throw_bad_function_callv(void)
{ pxx_cxx_throw_vptr(_ZTVSt17bad_function_call, _ZTISt17bad_function_call,
                     _ZNSt17bad_function_callD1Ev); }
__attribute__((weak)) void _ZSt21__throw_bad_exceptionv(void)
{ pxx_cxx_throw_vptr(_ZTVSt13bad_exception, _ZTISt13bad_exception, _ZNSt13bad_exceptionD1Ev); }

__attribute__((weak)) void _ZSt19__throw_logic_errorPKc(const char *m)
{ pxx_cxx_throw_msg(_ZNSt11logic_errorC1EPKc, _ZTISt11logic_error, _ZNSt11logic_errorD1Ev, m); }
__attribute__((weak)) void _ZSt20__throw_domain_errorPKc(const char *m)
{ pxx_cxx_throw_msg(_ZNSt12domain_errorC1EPKc, _ZTISt12domain_error, _ZNSt12domain_errorD1Ev, m); }
__attribute__((weak)) void _ZSt24__throw_invalid_argumentPKc(const char *m)
{ pxx_cxx_throw_msg(_ZNSt16invalid_argumentC1EPKc, _ZTISt16invalid_argument,
                    _ZNSt16invalid_argumentD1Ev, m); }
__attribute__((weak)) void _ZSt20__throw_length_errorPKc(const char *m)
{ pxx_cxx_throw_msg(_ZNSt12length_errorC1EPKc, _ZTISt12length_error, _ZNSt12length_errorD1Ev, m); }
__attribute__((weak)) void _ZSt20__throw_out_of_rangePKc(const char *m)
{ pxx_cxx_throw_msg(_ZNSt12out_of_rangeC1EPKc, _ZTISt12out_of_range, _ZNSt12out_of_rangeD1Ev, m); }
#ifdef PXX_CXXRT_FREESTANDING
/* Freestanding has no <stdarg.h> (pxx's va_start needs crtl's bridge, which
   that header brings). libstdc++ passes this function only integers and
   pointers (%zu, %lu, %s), and those travel as the first fixed parameters
   would -- in registers on x86-64 and aarch64, on the stack in order on
   i386 -- so four fixed ones read them, and snprintf takes the extras it
   does not need. */
__attribute__((weak)) void _ZSt24__throw_out_of_range_fmtPKcz(const char *fmt, unsigned long a1, unsigned long a2,
                                        unsigned long a3, unsigned long a4)
{
  char buf[512];
  snprintf(buf, sizeof buf, fmt, a1, a2, a3, a4);
  pxx_cxx_throw_msg(_ZNSt12out_of_rangeC1EPKc, _ZTISt12out_of_range, _ZNSt12out_of_rangeD1Ev, buf);
}
#else
__attribute__((weak)) void _ZSt24__throw_out_of_range_fmtPKcz(const char *fmt, ...)
{
  char buf[512];
  __builtin_va_list ap;
  __builtin_va_start(ap, fmt);
  vsnprintf(buf, sizeof buf, fmt, ap);
  __builtin_va_end(ap);
  pxx_cxx_throw_msg(_ZNSt12out_of_rangeC1EPKc, _ZTISt12out_of_range, _ZNSt12out_of_rangeD1Ev, buf);
}
#endif
__attribute__((weak)) void _ZSt21__throw_runtime_errorPKc(const char *m)
{ pxx_cxx_throw_msg(_ZNSt13runtime_errorC1EPKc, _ZTISt13runtime_error, _ZNSt13runtime_errorD1Ev, m); }
__attribute__((weak)) void _ZSt19__throw_range_errorPKc(const char *m)
{ pxx_cxx_throw_msg(_ZNSt11range_errorC1EPKc, _ZTISt11range_error, _ZNSt11range_errorD1Ev, m); }
__attribute__((weak)) void _ZSt22__throw_overflow_errorPKc(const char *m)
{ pxx_cxx_throw_msg(_ZNSt14overflow_errorC1EPKc, _ZTISt14overflow_error, _ZNSt14overflow_errorD1Ev, m); }
__attribute__((weak)) void _ZSt23__throw_underflow_errorPKc(const char *m)
{ pxx_cxx_throw_msg(_ZNSt15underflow_errorC1EPKc, _ZTISt15underflow_error,
                    _ZNSt15underflow_errorD1Ev, m); }

/* The four whose objects carry an std::error_code (texts and categories as
   libstdc++ 15 raises them, measured). ios_base::failure and regex_error have
   exported constructors; system_error and future_error are built the way
   their inline constructors build them: the base class from the message,
   then the class's own vptr and the error_code after it. */
static void pxx_cxx_throw_ios(const char *m, struct pxx_cxx_error_code ec) __attribute__((noreturn));
static void pxx_cxx_throw_ios(const char *m, struct pxx_cxx_error_code ec)
{
  void *obj = pxx_cxx_alloc_exception(32);
  _ZNSt8ios_base7failureB5cxx11C1EPKcRKSt10error_code(obj, m, &ec);
  pxx_cxx_throw(obj, _ZTINSt8ios_base7failureB5cxx11E, _ZNSt8ios_base7failureB5cxx11D1Ev);
}
__attribute__((weak)) void _ZSt19__throw_ios_failurePKc(const char *m)
{
  struct pxx_cxx_error_code ec;
  ec.value = 1;                                  /* io_errc::stream */
  ec.cat = _ZSt17iostream_categoryv();
  pxx_cxx_throw_ios(m, ec);
}
__attribute__((weak)) void _ZSt19__throw_ios_failurePKci(const char *m, int err)
{
  struct pxx_cxx_error_code ec;
  ec.value = err;
  ec.cat = _ZNSt3_V216generic_categoryEv();
  pxx_cxx_throw_ios(m, ec);
}
__attribute__((weak)) void _ZSt20__throw_system_errori(int err)
{
  void *obj = pxx_cxx_alloc_exception(32);
  struct pxx_cxx_error_code *ec = (struct pxx_cxx_error_code *)((char *)obj + 16);
  _ZNSt13runtime_errorC1EPKc(obj, strerror(err));   /* generic_category().message */
  *(const void **)obj = &_ZTVSt12system_error[2];
  ec->value = err;
  ec->cat = _ZNSt3_V216generic_categoryEv();
  pxx_cxx_throw(obj, _ZTISt12system_error, _ZNSt12system_errorD1Ev);
}
__attribute__((weak)) void _ZSt20__throw_future_errori(int code)
{
  static const char *const msg[5] = { "Unknown error", "Future already retrieved",
    "Promise already satisfied", "No associated state", "Broken promise" };
  char buf[96];
  void *obj = pxx_cxx_alloc_exception(32);
  struct pxx_cxx_error_code *ec = (struct pxx_cxx_error_code *)((char *)obj + 16);
  snprintf(buf, sizeof buf, "std::future_error: %s", msg[code >= 1 && code <= 4 ? code : 0]);
  _ZNSt11logic_errorC1EPKc(obj, buf);
  *(const void **)obj = &_ZTVSt12future_error[2];
  ec->value = code;
  ec->cat = _ZSt15future_categoryv();
  pxx_cxx_throw(obj, _ZTISt12future_error, _ZNSt12future_errorD1Ev);
}
__attribute__((weak)) void _ZSt19__throw_regex_errorNSt15regex_constants10error_typeE(int code)
{
  void *obj = pxx_cxx_alloc_exception(24);
  _ZNSt11regex_errorC1ENSt15regex_constants10error_typeE(obj, code);
  pxx_cxx_throw(obj, _ZTISt11regex_error, _ZNSt11regex_errorD1Ev);
}

/* std::uncaught_exceptions() / std::uncaught_exception(): the library's read
   ITS exception globals, which this runtime never touches */
__attribute__((weak)) int _ZSt19uncaught_exceptionsv(void) { return pxx_cxx_st.uncaught; }
__attribute__((weak)) _Bool _ZSt18uncaught_exceptionv(void) { return pxx_cxx_st.uncaught > 0; }

/* ---- operator new / delete ---------------------------------------------
   Ours, so allocation failure becomes this runtime's std::bad_alloc (the
   library's own operator new throws through its unwinder, which no setjmp
   frame can catch) and every new pairs with this delete, library-internal
   allocations included. */
static void *pxx_cxx_new(size_t n)
{
  void *p;
  if (n == 0) n = 1;
  for (;;) {
    pxx_cxx_new_handler h;
    p = malloc(n);
    if (p) return p;
    h = _ZSt15get_new_handlerv();
    if (!h) _ZSt17__throw_bad_allocv();
    h();
  }
}
/* PXX_USER_<name>: the unit defines that function itself (a program's
   replacement ::operator new / delete, [replacement.functions]); the C++
   front end defines the macro, and the weak default is left out, so the
   program's is the one strong definition and every call reaches it */
#ifndef PXX_USER__Znwm
__attribute__((weak)) void *_Znwm(size_t n) { return pxx_cxx_new(n); }
#else
void *_Znwm(size_t n);
#endif
/* the defaults of the others call the replaceable single-object forms
   ([new.delete.array], [new.delete.single]): a program's own operator
   new / delete sees every array and sized one too, as with libstdc++ */
#ifndef PXX_USER__Znam
__attribute__((weak)) void *_Znam(size_t n) { return _Znwm(n); }
#else
void *_Znam(size_t n);
#endif
#ifndef PXX_USER__ZnwmRKSt9nothrow_t
__attribute__((weak)) void *_ZnwmRKSt9nothrow_t(size_t n, const void *nt) { (void)nt; return malloc(n ? n : 1); }
#else
void *_ZnwmRKSt9nothrow_t(size_t n, const void *nt);
#endif
#ifndef PXX_USER__ZnamRKSt9nothrow_t
__attribute__((weak)) void *_ZnamRKSt9nothrow_t(size_t n, const void *nt) { (void)nt; return malloc(n ? n : 1); }
#else
void *_ZnamRKSt9nothrow_t(size_t n, const void *nt);
#endif
#ifndef PXX_USER__ZdlPv
__attribute__((weak)) void _ZdlPv(void *p) { free(p); }
#else
void _ZdlPv(void *p);
#endif
#ifndef PXX_USER__ZdaPv
__attribute__((weak)) void _ZdaPv(void *p) { _ZdlPv(p); }
#else
void _ZdaPv(void *p);
#endif
#ifndef PXX_USER__ZdlPvm
__attribute__((weak)) void _ZdlPvm(void *p, size_t n) { (void)n; _ZdlPv(p); }
#else
void _ZdlPvm(void *p, size_t n);
#endif
#ifndef PXX_USER__ZdaPvm
__attribute__((weak)) void _ZdaPvm(void *p, size_t n) { (void)n; _ZdaPv(p); }
#else
void _ZdaPvm(void *p, size_t n);
#endif
#ifndef PXX_USER__ZdlPvRKSt9nothrow_t
__attribute__((weak)) void _ZdlPvRKSt9nothrow_t(void *p, const void *nt) { (void)nt; _ZdlPv(p); }
#else
void _ZdlPvRKSt9nothrow_t(void *p, const void *nt);
#endif
#ifndef PXX_USER__ZdaPvRKSt9nothrow_t
__attribute__((weak)) void _ZdaPvRKSt9nothrow_t(void *p, const void *nt) { (void)nt; _ZdaPv(p); }
#else
void _ZdaPvRKSt9nothrow_t(void *p, const void *nt);
#endif
