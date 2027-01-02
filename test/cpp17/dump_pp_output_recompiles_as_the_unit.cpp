// --dump-pp output fed back as the source compiles as the unit did: the
// stdarg and complex blocks pxx pulls in above their first use are in the
// dump already, and were pulled a second time ("redefinition").
#include <cstdarg>
#include <complex>
#include <cstdio>
#include <string>
static int sum(int n, ...) {
  va_list ap;
  va_start(ap, n);
  int s = 0;
  for (int i = 0; i < n; i++) s += va_arg(ap, int);
  va_end(ap);
  return s;
}
int main() {
  std::complex<double> z(1, 2);
  std::string s = "ok";
  std::printf("%d %g %s\n", sum(3, 1, 2, 3), (z * z).imag(), s.c_str());
}
