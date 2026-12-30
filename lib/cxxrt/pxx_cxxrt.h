/* SPDX-License-Identifier: Zlib */
/* lib/cxxrt: C++ exceptions for pxx, on setjmp/longjmp.

   The C++17 frontend lowers C++ to C; this is the run-time half of its
   exception handling (feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx,
   workstream C). Owner decision 2026-12-08: setjmp-based -- a try block and a
   scope with destructors register at run time; a throw longjmps to the
   nearest try block and runs the destructors registered above it.

   Types are libstdc++'s: a thrown object is described by its Itanium
   std::type_info, and a handler matches through the catch type's own
   virtual type_info::__do_catch -- the same test g++'s personality routine
   makes, so base classes, pointer conversions and qualification work the
   way g++ does, for library and program classes alike.

   THE LOWERING (what the emitter writes; `volatile` on locals a handler
   reads after being changed in the try body, as for any setjmp):

     { pxx_cxx_frame f_;
       if (setjmp(f_.jb) == 0) {
         pxx_cxx_try_enter(&f_);
         ...body...
         pxx_cxx_try_leave(&f_);
       } else {
         void *adj_;
         if (pxx_cxx_catch_match(&_ZTI1A, &adj_)) {      catch (A &a)
           pxx_cxx_begin_catch();
           ...handler, `a` is *(A *)adj_...
           pxx_cxx_end_catch();
         } else if (pxx_cxx_catch_match(0, &adj_)) {     catch (...)
           pxx_cxx_begin_catch(); ... pxx_cxx_end_catch();
         } else
           pxx_cxx_resume();                            no handler: keep going
       } }

   A local with a destructor:

     T x; T_ctor(&x); pxx_cxx_cleanup c_; pxx_cxx_cleanup_push(&c_, T_dtor_thunk, &x);
     ... scope ...
     pxx_cxx_cleanup_pop(&c_, 1);          normal exit: pop and run it

   throw e;   ->  p = pxx_cxx_alloc_exception(sizeof(E)); construct E at p;
                  pxx_cxx_throw(p, &_ZTI1E, E_dtor_thunk);
   throw;     ->  pxx_cxx_rethrow();

   A noexcept function's body (a throw escaping it terminates): a guard
   frame, entered without setjmp -- a throw that reaches it terminates there,
   before any destructor runs (as g++ does; [except.terminate] leaves it to
   the implementation), and every exit leaves it like a try body:

     pxx_cxx_frame f_; pxx_cxx_noexcept_enter(&f_);  ...body...  pxx_cxx_try_leave(&f_);

   A `return` from inside any try body must call pxx_cxx_try_leave first
   (and pop the cleanups it passes), as the normal end does.

   Known imperfection (accepted in the plan): a throw that crosses frames
   INSIDE libstdc++.so skips their destructors. Errors the library raises
   through std::__throw_* become throws of this runtime (lib/cxxrt defines
   those functions; the executable exports them, so the library calls ours).
   Not interposed, so still the library's own C++ throw (and so terminate):
   std::ios_base::failure, std::system_error, std::future_error and
   std::regex_error. */
#ifndef PXX_CXXRT_H
#define PXX_CXXRT_H 1

/* PXX_CXXRT_FREESTANDING: the C++17 frontend puts this runtime in front of
   the C it emits, which a C++ program's own declarations follow (taken from
   glibc's headers, spelled the frontend's way). No libc header is included
   then, so nothing here can clash with them: the few libc names used are
   declared below and in pxx_cxxrt.c, and setjmp is pxx's own primitive.
   Without it (a C program including this file, as the tests do) the
   ordinary headers. */
#ifdef PXX_CXXRT_FREESTANDING
typedef unsigned long size_t;
struct __jmp_buf_tag { long __jb[16]; };
typedef struct __jmp_buf_tag jmp_buf[1];
extern int __pxx_setjmp(void *env);
extern void __pxx_longjmp(void *env, int val);
#define setjmp(env) __pxx_setjmp(env)
#define longjmp(env, val) __pxx_longjmp((env), val)
#else
#include <stddef.h>
#include <setjmp.h>
#endif

typedef struct pxx_cxx_cleanup {
  void (*fn)(void *);
  void *obj;
  struct pxx_cxx_cleanup *prev;
} pxx_cxx_cleanup;

typedef struct pxx_cxx_frame {
  jmp_buf jb;
  struct pxx_cxx_frame *prev;
  pxx_cxx_cleanup *cleanup_mark;   /* the cleanup stack when the try began */
  int guard;                       /* a noexcept function's frame: a throw terminates */
} pxx_cxx_frame;

void *pxx_cxx_alloc_exception(size_t size);
void pxx_cxx_free_exception(void *obj);
void pxx_cxx_throw(void *obj, const void *type_info, void (*dtor)(void *)) __attribute__((noreturn));
void pxx_cxx_rethrow(void) __attribute__((noreturn));

void pxx_cxx_try_enter(pxx_cxx_frame *f);
void pxx_cxx_noexcept_enter(pxx_cxx_frame *f);
void pxx_cxx_try_leave(pxx_cxx_frame *f);
int pxx_cxx_catch_match(const void *catch_type_info, void **adjusted);
void pxx_cxx_begin_catch(void);
void pxx_cxx_end_catch(void);
void pxx_cxx_resume(void) __attribute__((noreturn));

void pxx_cxx_cleanup_push(pxx_cxx_cleanup *c, void (*fn)(void *), void *obj);
void pxx_cxx_cleanup_pop(pxx_cxx_cleanup *c, int run);
/* unlink c wherever it is on the chain, without running it: a
   full-expression's temporary destroyed normally, its record pushed in
   construction order and dropped in destruction order */
void pxx_cxx_cleanup_drop(pxx_cxx_cleanup *c);

/* the exception a handler is handling (its object), or 0 */
void *pxx_cxx_current_exception(void);
int pxx_cxx_uncaught_exceptions(void);
void pxx_cxx_terminate(void) __attribute__((noreturn));
void pxx_cxx_noexcept_violation(void) __attribute__((noreturn));

#endif
