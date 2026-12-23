#include <stdio.h>
#define P(z) printf ("(%g %g) ", (double) __real__ (z), (double) __imag__ (z))
double _Complex f (double _Complex z) { return -z; } float _Complex ff (int i) { float _Complex r = i; __imag__ r = i + 1; return r; }
struct s { int k; float _Complex z; } gs[2] = { { 1, 2.5 }, { 2, 1.0iF } };
int main (void) { double _Complex q = 1, a[2] = { 1, 2.5 }, b = 2.0f; float _Complex g = q, h[2] = { q, 3 }; long double _Complex l = 4; struct s u = { 7, 1.0i }; int n = 6; double _Complex v = n; double _Complex w = ff (2), *pw = &w;
  P (q); P (a[1]); P (b); P (g); P (h[0]); P (h[1]); P (l); P (u.z); P (v); P (w); P (f (w)); P (gs[0].z); P (gs[1].z); P (ff (4)); __real__ *pw = 9; __imag__ a[1] = 8; __real__ u.z -= 1; P (*pw); P (a[1]); P (u.z); P (-g); P (n); P (~0 + 2.5);
  printf ("%d %d %d\n", (int) sizeof (__real__ g), (int) sizeof (__imag__ w), __real__ l == 4); return 0; }
