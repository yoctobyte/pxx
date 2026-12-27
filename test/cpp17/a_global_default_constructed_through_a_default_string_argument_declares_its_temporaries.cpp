#include <cstdio>
#include <functional>
#include <string>
// a global whose constructor takes a std::string by value with a default
// argument "" (llvm ExitOnError ExitOnErr; at namespace scope, every
// llvm tool's main file): the default's temporary in the static
// initializer
class EOE {
public:
  EOE(std::string Banner = "", int Code = 1) : B(std::move(Banner)), C(Code), H([](int) { return 0; }) {}
  std::string B; int C; std::function<int(int)> H;
};
EOE E;
EOE F("x: ");
int main() { std::printf("[%s] %d [%s] %d\n", E.B.c_str(), E.C, F.B.c_str(), F.H(3)); }
