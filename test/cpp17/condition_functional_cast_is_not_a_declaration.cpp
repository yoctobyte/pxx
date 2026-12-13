// `switch (uint8_t (Input[0]))`: a condition that declares needs an
// initializer (`T x = e`, `T x {e}`), so a type followed by `(` is a
// functional cast. pxx declared `uint8_t Input[0]`, which shadowed the
// parameter (llvm YAMLParser.cpp: "member access on a non-class (array 0
// of unsigned char)" at the next `Input.size ()`).
#include <cstdint>
#include <cstdio>
#include <string>
static int enc(const std::string &Input) {
  switch (uint8_t(Input[0])) {
  case 0x00:
    if (Input.size() >= 2 && uint8_t(Input[1]) == 0xFE) return 4;
    return 1;
  case 0xEF: return 3;
  }
  if (int(Input.size()) > 2) return 7;
  while (unsigned(Input.size()) == 0) return 9;
  return 0;
}
int main() {
  std::string a("\0\xFE", 2), b("\xEF"), c("xyz");
  int t = 0;
  if (int k = enc(c)) t += k;
  switch (unsigned m = enc(b); m) { case 3: t += 30; break; default: break; }
  std::printf("%d %d %d %d\n", enc(a), enc(b), enc(c), t);
  return 0;
}
