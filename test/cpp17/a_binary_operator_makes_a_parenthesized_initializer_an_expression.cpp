#include <cstdio>
#include <string>
// `T x (std::string (*argv) + "...")`: the binary + makes the
// parenthesized list an expression, x a variable (llvm lli, llvm-lto,
// llvm-extract: ExitOnError ExitOnErr (std::string (*argv) + ": ..."))
struct Exit { std::string b; explicit Exit(std::string s) : b(std::move(s)) {} };
int main(int argc, char **argv) {
  (void)argc;
  const char *names[] = {"prog"};
  argv = (char **)names;
  Exit e(std::string(*argv) + ": error: ");
  Exit f(std::string(*argv) + ": file '" + "x" + "': ");
  std::printf("%s|%s\n", e.b.c_str(), f.b.c_str());
}
