// gcc's __real__ and __imag__, which libstdc++'s <complex> is written in
// (complex<double>::real () is `__real__ _M_value`, real (double) assigns
// it): an lvalue of the part of a _Complex, the operand itself of a real
// one. pxx printed them as a call, and the C front had no __real__
// (fmt std-test, which formats std::complex).
#include <complex>
#include <cstdio>

int main () {
  std::complex<double> z (3.0, -4.0);
  std::printf ("%.1f %.1f\n", z.real (), z.imag ());
  z.real (1.5);
  z.imag (2.5);
  std::printf ("%.1f %.1f\n", z.real (), z.imag ());
  std::complex<float> f (0.5f, 0.25f);
  std::printf ("%.2f %.2f\n", (double) f.real (), (double) f.imag ());
  _Complex double c = z.__rep ();
  __real__ c = 7.0;
  __imag__ c += 1.0;
  std::printf ("%.1f %.1f\n", __real__ c, __imag__ c);
  double r = 2.0;
  std::printf ("%.1f %.1f\n", __real__ r, (double) __imag__ r);
  return 0;
}
