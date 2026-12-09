// goto and labels (in a plain function, a function template and a member
// of a class template), and an extern array of unknown bound used before
// its definition (gcc's `extern struct prime_ent const prime_tab[]`).
// goto was emitted as `goto L-1` (the label never bound); the array had no
// mangled name ("array of unknown bound"), so its uses named `cxd<n>_`.
#include <stdio.h>

struct prime_ent { int prime; };
extern struct prime_ent const prime_tab[];

int plain(int x) { if (x > 2) goto big; return 1; big: return 2; }
template <class T> int tmpl(T x) { if (x > 2) goto big; return 1; big: return 2; }
template <class T> struct S {
  int g(T x) {
    if (x) goto out;
    x = 5;
  out:
    return (int)x;
  }
};
template <class T> int prime_at(T i) { return prime_tab[i].prime; }

struct prime_ent const prime_tab[] = { {7}, {11} };

int main() {
  S<int> s;
  printf("%d %d %d %d %d %d %d %d\n", plain(1), plain(3), tmpl(1), tmpl(3), s.g(0), s.g(4),
         prime_at(0), prime_at(1));
  return 0;
}
