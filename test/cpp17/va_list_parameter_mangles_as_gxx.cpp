// A function taking a va_list mangles as g++'s: the psABI's element type
// is __va_list_tag, so `int sum (int, va_list)` is _Z3sumiP13__va_list_tag.
// pxx spelled it with crtl's tag, __pxx_va_elem, so pxx and g++ objects
// of gcc (diagnostic_context::diagnostic_impl) did not link together.
// The second declaration names the g++ symbol; it links only if pxx
// defines sum under that name.
#include <cstdarg>
#include <cstdio>

int sum (int n, va_list ap)
{
  int s = 0;
  for (int i = 0; i < n; i++)
    s += va_arg (ap, int);
  return s;
}

extern int sum_by_gxx_name (int, va_list) __asm__ ("_Z3sumiP13__va_list_tag");

static int call (int n, ...)
{
  va_list ap;
  va_start (ap, n);
  int r = sum_by_gxx_name (n, ap);
  va_end (ap);
  return r;
}

int main ()
{
  std::printf ("%d\n", call (3, 10, 20, 12));
  return 0;
}
