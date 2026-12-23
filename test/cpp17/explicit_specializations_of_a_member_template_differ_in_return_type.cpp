// [temp.expl.spec]: explicit specializations of a member function template,
// defined out of class with no template arguments written, are deduced from
// their return types and may differ in that alone. pxx took the second for a
// redeclaration of the first ("a member cannot be overloaded on its return
// type"): the double body defined get<int>, and get<double> was an undefined
// symbol at run time.
#include <cstdio>

struct J {
  int kind;
  template <typename T> T get () const;
  template <typename T> T scaled (int by);
};

template <> int J::get () const { return kind; }
template <> double J::get () const { return kind * 1.5; }
template <> char J::get () const { return (char) ('a' + kind); }

// declared first, defined after: still one specialization each
template <> long J::scaled (int by);
template <> float J::scaled (int by);
template <> long J::scaled (int by) { return (long) kind * by; }
template <> float J::scaled (int by) { return kind * by * 0.25f; }

int main () {
  J j {4};
  std::printf ("%d %.1f %c\n", j.get<int> (), j.get<double> (), j.get<char> ());
  std::printf ("%ld %.2f\n", j.scaled<long> (3), (double) j.scaled<float> (3));
  return 0;
}
