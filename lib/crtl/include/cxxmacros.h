/* cxxmacros.h -- C++ idioms for plain C, as far as the preprocessor goes.

   The other half of pxx's C++ story: the C++ frontend (compiler/cxxfront.inc)
   lowers C++ source to C the way Cfront did; this header gives C code the
   same shapes by hand, with macros. Everything here is ordinary GNU C11
   (statement expressions, __typeof__, _Generic, __attribute__((cleanup)),
   setjmp), so it builds the same with pxx, gcc and clang.

     classes, inheritance   CX_CLASS, CX_BASE, CX_UPCAST, CX_CONTAINER_OF
     virtual functions      CX_VTABLE, CX_VPTR, CX_VCALL, CX_VCALL_AS, CX_SELF
     construct / destroy    CX_NEW, CX_DELETE, CX_DELETE_V
     RAII (scope-bound)     CX_SCOPED, CX_AUTOFREE
     templates              CX_VECTOR_DEFINE, cx_vec(T), cx_max, cx_min, cx_swap
     overloading            CX_OVERLOAD (on _Generic)
     exceptions             CX_TRY / CX_CATCH / CX_END_TRY, CX_THROW, CX_RETHROW,
                            CX_LEAVE_TRY
     namespaces             CX_NS

   Where macros stop -- what C++ does that this cannot:
   - nothing is implicit: no implicit `this`, no implicit constructor or
     destructor calls except through CX_SCOPED, no implicit upcast of a
     pointer to a further base (single inheritance only, base first);
   - no operator overloading, no access control, no overloading on more than
     the static type of ONE argument (_Generic);
   - exceptions are setjmp/longjmp: a throw does NOT run the CX_SCOPED
     destructors of the frames it unwinds, locals modified after CX_TRY must be
     `volatile` to be read in CX_CATCH, the handler stack is per program (not
     per thread), and only an int code plus a message travels;
   - "templates" are instantiated by hand, once per type, and the type must be
     one identifier (typedef `char *` first).
   feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c */
#ifndef PXX_CXXMACROS_H
#define PXX_CXXMACROS_H

#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <setjmp.h>

/* ---- classes and single inheritance ----------------------------------------
   CX_CLASS(Circle) { CX_BASE(Shape); double r; };
   The base is the first member, so a Circle * IS a Shape * after a cast. */
#define CX_CLASS(T) typedef struct T T; struct T
#define CX_BASE(B) B base
#define CX_UPCAST(B, p) ((B *)(p))
#define CX_DOWNCAST(T, p) ((T *)(p))
#define CX_CONTAINER_OF(ptr, T, member) ((T *)(void *)((char *)(ptr) - offsetof(T, member)))

/* ---- virtual functions ------------------------------------------------------
   CX_VTABLE(Shape) { double (*area)(const Shape *self); void (*destroy)(Shape *self); };
   CX_CLASS(Shape) { CX_VPTR(Shape); int id; };
   A derived class's vtable starts with its base's: CX_VTABLE(Circle) { Shape_vtbl base; ... }.
   CX_VCALL(Shape, p, area) calls through the root class's slot;
   CX_VCALL_AS(Circle, Shape, p, grow, 2.0) a slot the derived vtable added. */
#define CX_VTABLE(T) typedef struct T##_vtbl T##_vtbl; struct T##_vtbl
#define CX_VPTR(T) const T##_vtbl *vptr
#define CX_VCALL(Root, p, m, ...) \
    ({ Root *cx_vp_ = (Root *)(p); cx_vp_->vptr->m(cx_vp_, ##__VA_ARGS__); })
#define CX_VCALL_AS(T, Root, p, m, ...) \
    ({ Root *cx_vp_ = (Root *)(p); ((const T##_vtbl *)cx_vp_->vptr)->m(cx_vp_, ##__VA_ARGS__); })
/* inside an override taking `Root *self_`: the object as its own class */
#define CX_SELF(T, from) T *self = (T *)(from)

/* ---- construction and destruction ------------------------------------------
   Each class provides `T *T_init(T *self, args...)` and `void T_fini(T *self)`.
   CX_NEW(T, args...) allocates and initialises; CX_DELETE(T, p) finalises
   and frees (null is fine); CX_DELETE_V(Root, p) goes through the vtable's
   `destroy` slot -- the virtual destructor. */
#define CX_NEW(T, ...) T##_init((T *)cx_alloc_(sizeof(T)), ##__VA_ARGS__)
#define CX_DELETE(T, p) \
    do { T *cx_dp_ = (p); if (cx_dp_) { T##_fini(cx_dp_); free(cx_dp_); } } while (0)
#define CX_DELETE_V(Root, p) \
    do { Root *cx_dp_ = (Root *)(p); if (cx_dp_) { cx_dp_->vptr->destroy(cx_dp_); free(cx_dp_); } } while (0)

static inline void *cx_alloc_(size_t n)
{
    void *p = calloc(1, n);
    if (!p) { fputs("cxxmacros: out of memory\n", stderr); abort(); }
    return p;
}

/* ---- RAII -------------------------------------------------------------------
   CX_SCOPED(Buffer, b, 64);   -- a Buffer b, Buffer_init(&b, 64) now,
                                  Buffer_fini(&b) when b leaves its scope
                                  (block end, return, break, continue).
   char *s CX_AUTOFREE = malloc(10);  -- free(s) at scope exit. */
#define CX_SCOPED(T, name, ...) \
    T name __attribute__((cleanup(T##_fini))); T##_init(&name, ##__VA_ARGS__)
#define CX_AUTOFREE __attribute__((cleanup(cx_autofree_)))
static inline void cx_autofree_(void *pp) { free(*(void **)pp); }

/* ---- templates by token pasting --------------------------------------------
   CX_VECTOR_DEFINE(int) once per element type, then cx_vec(int) v = {0};
   cx_vec_push(int, &v, 3); cx_vec_at(&v, 0); v.len; cx_vec_free(int, &v); */
#define cx_vec(T) struct cx_vec_##T
#define CX_VECTOR_DEFINE(T)                                                     \
    struct cx_vec_##T { T *data; size_t len, cap; };                            \
    static inline void cx_vec_##T##_push(struct cx_vec_##T *v, T x)             \
    {                                                                           \
        if (v->len == v->cap) {                                                 \
            size_t nc = v->cap ? v->cap * 2 : 4;                                \
            T *nd = (T *)realloc(v->data, nc * sizeof(T));                      \
            if (!nd) { fputs("cxxmacros: out of memory\n", stderr); abort(); }  \
            v->data = nd;                                                       \
            v->cap = nc;                                                        \
        }                                                                       \
        v->data[v->len++] = x;                                                  \
    }                                                                           \
    static inline void cx_vec_##T##_free(struct cx_vec_##T *v)                  \
    {                                                                           \
        free(v->data);                                                          \
        v->data = 0;                                                            \
        v->len = v->cap = 0;                                                    \
    }
#define cx_vec_push(T, v, x) cx_vec_##T##_push((v), (x))
#define cx_vec_free(T, v) cx_vec_##T##_free(v)
#define cx_vec_at(v, i) ((v)->data[i])
#define cx_vec_each(T, it, v) for (T *it = (v)->data; it < (v)->data + (v)->len; it++)

/* function templates: one body, every type, each argument evaluated once */
#define cx_max(a, b) ({ __typeof__(a) cx_a_ = (a); __typeof__(b) cx_b_ = (b); cx_a_ > cx_b_ ? cx_a_ : cx_b_; })
#define cx_min(a, b) ({ __typeof__(a) cx_a_ = (a); __typeof__(b) cx_b_ = (b); cx_a_ < cx_b_ ? cx_a_ : cx_b_; })
#define cx_swap(a, b) do { __typeof__(a) cx_t_ = (a); (a) = (b); (b) = cx_t_; } while (0)

/* ---- overloading on one argument's type ------------------------------------
   #define show(x) CX_OVERLOAD(x, int: show_int, double: show_double)(x) */
#define CX_OVERLOAD(x, ...) _Generic((x), __VA_ARGS__)

/* ---- exceptions on setjmp/longjmp ------------------------------------------
   CX_TRY {
       ... CX_THROW(42, "why"); ...
   } CX_CATCH(code) {
       ... cx_what() is the message; CX_RETHROW(code) passes it outward ...
   } CX_END_TRY;
   A throw with no CX_TRY around it prints the message and aborts.
   Leaving the TRY body early (return, goto, break) must go through
   CX_LEAVE_TRY first -- `CX_LEAVE_TRY; return x;` -- or the handler stays
   registered and a later throw jumps into a finished frame. Leaving from
   the CATCH body needs nothing: the throw already unregistered it. */
typedef struct cx_try_frame_ {
    jmp_buf jb;
    struct cx_try_frame_ *prev;
} cx_try_frame_;

/* one handler stack per program, whichever translation unit includes this first */
__attribute__((weak)) cx_try_frame_ *cx_try_top_;
__attribute__((weak)) const char *cx_try_what_;

static inline const char *cx_what(void) { return cx_try_what_ ? cx_try_what_ : ""; }

static inline void cx_throw_(int code, const char *what)
{
    cx_try_frame_ *f = cx_try_top_;
    cx_try_what_ = what;
    if (!f) {
        fprintf(stderr, "cxxmacros: uncaught exception %d: %s\n", code, cx_what());
        abort();
    }
    cx_try_top_ = f->prev;
    longjmp(f->jb, code ? code : -1);
}

#define CX_TRY                                                   \
    {                                                            \
        cx_try_frame_ cx_tf_;                                    \
        int cx_tc_;                                              \
        cx_tf_.prev = cx_try_top_;                               \
        cx_try_top_ = &cx_tf_;                                   \
        cx_tc_ = setjmp(cx_tf_.jb);                              \
        if (cx_tc_ == 0) {
#define CX_CATCH(code)                                           \
            cx_try_top_ = cx_tf_.prev;                           \
        } else {                                                 \
            int code = cx_tc_;                                   \
            (void)code;
#define CX_END_TRY                                               \
        }                                                        \
    }
#define CX_LEAVE_TRY (cx_try_top_ = cx_tf_.prev)
#define CX_THROW(code, what) cx_throw_((code), (what))
#define CX_RETHROW(code) cx_throw_((code), cx_try_what_)

/* ---- namespaces ---------------------------------------------------------------
   int CX_NS(geo, area)(void);  is  int geo__area(void); */
#define CX_NS(ns, name) ns##__##name

#endif
