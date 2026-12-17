// A by-reference lambda capture of a pointer, indexed: the C++ frontend
// writes `(*(this)->__cap_argv)[(*(this)->__cap_i)]`, and the C stage
// stepped one byte for a dereferenced member. Printing argv[i] crashed
// (llvm ParseCommandLineOptions' ReportUnknownArgument, CommandLineTest).
#include <cstdio>
static int parse(int argc, const char *const *argv)
{
  int n = 0;
  for (int i = 1; i != argc; ++i) {
    auto report = [&]() { std::printf("[%s]\n", argv[i]); ++n; };
    report();
  }
  return n;
}
int main()
{
  const char *args[] = {"prog", "sc1", "-sc2"};
  double d[3] = {0.5, 1.5, 2.5};
  double *pd = d;
  int k = 2;
  auto get = [&]() { return pd[k]; };
  std::printf("%d %g\n", parse(3, args), get());
  return 0;
}
