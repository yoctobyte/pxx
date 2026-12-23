#include <stdio.h>
typedef long double L; typedef _Complex long double cl; typedef _Complex double cd;
struct s1 { L x; }; struct s2 { L x; int k; }; union u1 { L v; struct { unsigned long m; unsigned short e; } w; }; union u2 { L v; long a; }; struct s3 { struct s1 in; }; struct s4 { cl z; };
#define DECL(p) cl p##cmul (int a, cl z, double d, int k); L p##cabs1 (cl z); cd p##cdm (cd z, L k); struct s1 p##s1 (struct s1 a, int k); struct s2 p##s2 (struct s2 a, int k); \
 union u1 p##u1 (union u1 a, int k); union u2 p##u2 (union u2 a, int k); struct s3 p##s3 (int q, struct s3 a); struct s4 p##s4 (struct s4 a, L k); int p##run (void);
DECL (g) DECL (p)
#define DEF(p, o) \
cl p##cmul (int a, cl z, double d, int k) { cl r; __real__ r = __real__ z * k + a; __imag__ r = __imag__ z * d; return r; } \
L p##cabs1 (cl z) { return __real__ z - __imag__ z; } \
cd p##cdm (cd z, L k) { cd r; __real__ r = __real__ z * k; __imag__ r = __imag__ z + k; return r; } \
struct s1 p##s1 (struct s1 a, int k) { a.x += k; return a; } struct s2 p##s2 (struct s2 a, int k) { a.x *= k; a.k -= k; return a; } \
union u1 p##u1 (union u1 a, int k) { a.w.e += k; return a; } union u2 p##u2 (union u2 a, int k) { a.v += k; return a; } \
struct s3 p##s3 (int q, struct s3 a) { a.in.x -= q; return a; } struct s4 p##s4 (struct s4 a, L k) { __imag__ a.z += k; return a; } \
int p##run (void) { cl z, r; __real__ z = 1.1L; __imag__ z = -2.3L; r = o##cmul (3, z, 1.5, 4); printf ("%.20Lg %.20Lg %.20Lg\n", __real__ r, __imag__ r, o##cabs1 (z)); \
 cl (*fp) (int, cl, double, int) = o##cmul; r = fp (1, r, 0.5, 2); printf ("%.20Lg %.20Lg\n", __real__ r, __imag__ r); o##cmul (1, z, 2, 3); \
 cd w; __real__ w = 1.5; __imag__ w = 2.5; w = o##cdm (w, 0.3L); printf ("%.17g %.17g\n", __real__ w, __imag__ w); \
 struct s1 a = { 0.1L }; struct s2 b = { 0.7L, 9 }; union u1 u; u.v = 1.3L; union u2 v; v.v = 1.7L; struct s3 c = { { 2.9L } }; struct s4 e; __real__ e.z = 0.1L; __imag__ e.z = 0.2L; \
 struct s1 (*fs) (struct s1, int) = o##s1; printf ("%.20Lg %.20Lg ", o##s1 (a, 4).x, fs (a, 5).x); b = o##s2 (b, 3); printf ("%.20Lg %d ", b.x, b.k); u = o##u1 (u, 2); v = o##u2 (v, 6); c = o##s3 (7, c); e = o##s4 (e, 3); \
 printf ("%.20Lg %.20Lg %.20Lg %.20Lg %.20Lg\n", u.v, v.v, c.in.x, __real__ e.z, __imag__ e.z); return 0; }
