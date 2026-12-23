#include <stdio.h>
#include <stdint.h>
#include <string.h>
typedef char v16c __attribute__ ((vector_size (16)));
typedef uint8_t u8x16 __attribute__ ((vector_size (16), aligned (1), may_alias));
typedef uint32_t u32x4 __attribute__ ((vector_size (16)));
typedef uint64_t u64x2 __attribute__ ((vector_size (16)));
typedef uint32_t U32; typedef U32 u32x8 __attribute__ ((__vector_size__ (sizeof (U32) * 8)));
typedef float vec2 __attribute__ ((vector_size (8))), vec4 __attribute__ ((vector_size (16)));
typedef struct { vec4 col[4]; } mat4;
union u { u32x4 v; uint32_t e[4]; uint8_t b[16]; };
static inline u32x4 rotl (u32x4 x, int n) { return (x << n) | (x >> (32 - n)); }
#define QR(a, b, c, d) (a += b, d = rotl (d ^ a, 16), c += d, b = rotl (b ^ c, 12), a += b, d = rotl (d ^ a, 8), c += d, b = rotl (b ^ c, 7))
static void chacha (uint32_t out[16], const uint32_t in[16])
{
  u32x4 a, b, c, d, w0, w1, w2, w3; memcpy (&a, in, 16); memcpy (&b, in + 4, 16); memcpy (&c, in + 8, 16); memcpy (&d, in + 12, 16);
  w0 = a; w1 = b; w2 = c; w3 = d;
  for (int i = 0; i < 10; i++) {
    QR (a, b, c, d);
    b = __builtin_shuffle (b, (u32x4) { 1, 2, 3, 0 }); c = __builtin_shuffle (c, (u32x4) { 2, 3, 0, 1 }); d = __builtin_shuffle (d, (u32x4) { 3, 0, 1, 2 });
    QR (a, b, c, d);
    b = __builtin_shuffle (b, (u32x4) { 3, 0, 1, 2 }); c = __builtin_shuffle (c, (u32x4) { 2, 3, 0, 1 }); d = __builtin_shuffle (d, (u32x4) { 1, 2, 3, 0 });
  }
  a += w0; b += w1; c += w2; d += w3; memcpy (out, &a, 16); memcpy (out + 4, &b, 16); memcpy (out + 8, &c, 16); memcpy (out + 12, &d, 16);
}
static vec4 mulv (const mat4 *m, vec4 v) { vec4 r = { 0 }; for (int i = 0; i < 4; i++) r += m->col[i] * v[i]; return r; }
static size_t len16 (const char *s) { size_t n = 0; for (;; n += 16) { u8x16 c = *(const u8x16 *) (s + n); u64x2 z = (u64x2) (c == 0); if (z[0] | z[1]) return n + strlen (s + n); } }
int main (void)
{
  uint32_t in[16] = { 0x61707865, 0x3320646e, 0x79622d32, 0x6b206574 }, out[16]; for (int i = 4; i < 16; i++) in[i] = i * 0x01020304u; chacha (out, in);
  for (int i = 0; i < 16; i++) printf ("%08x%c", out[i], i % 8 == 7 ? '\n' : ' ');
  mat4 m = { { { 1, 0, 0, 0 }, { 0, 2, 0, 0 }, { 0, 0, 3, 0 }, { 1, 2, 3, 1 } } }; vec4 r = mulv (&m, (vec4) { 1, 1, 1, 1 }); printf ("%g %g %g %g\n", r[0], r[1], r[2], r[3]);
  static char buf[128] = "0123456789abcdefghijklmnopqrstuvwxyz"; printf ("%zu\n", len16 (buf + 1));
  v16c c = { 'a', -1, 127 }; c += c; printf ("%d %d %d\n", c[0], c[1], c[2]); printf ("%d\n", ((c < 0))[1]);
  union u x = { .v = { 1, 2, 3, 4 } }; x.v *= x.v; printf ("%u %u\n", x.e[3], x.b[8]);
  u32x8 w = { 1, 2, 3, 4, 5, 6, 7, 8 }; w -= 3; printf ("%u %u\n", w[0], w[7]); w = w > 5; printf ("%d %d\n", (int) w[0], (int) w[3]);
  vec2 p = { 3, 4 }; p *= p; printf ("%g\n", p[0] + p[1]); vec2 n = -(vec2) { 0, 1 }; printf ("%g %g\n", n[0], n[1]);
  u32x4 arr[3] = { [1] = { 1, 1, 1, 1 } }; arr[2] = arr[1] + 1; u32x4 *q = arr; q++; printf ("%u %u %zu\n", (*q)[0], q[1][3], sizeof arr);
  struct { int k; u32x4 v; } s, *sp = &s; sp->v = (u32x4) { 9, 8, 7, 6 }; sp->v[1] ^= 1; sp->v[3]--; int i = 3; printf ("%u %u %u\n", sp->v[1], sp->v[i], sp->v[0]);
  __attribute__ ((vector_size (16))) int d1 = { 1, 2 }, d2 = { 5 }; int d3 __attribute__ ((vector_size (8))) = { 7, 8 }; d1 += d2; printf ("%d %d %d %zu\n", d1[0], d1[1], d3[1], sizeof d3);
  u32x4 sv = __builtin_shufflevector ((u32x4) { 1, 2, 3, 4 }, (u32x4) { 5, 6, 7, 8 }, 7, 0, 5, 2); printf ("%u %u %u %u\n", sv[0], sv[1], sv[2], sv[3]);
  return 0;
}
