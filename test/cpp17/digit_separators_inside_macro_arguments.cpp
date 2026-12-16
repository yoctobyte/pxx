// A digit separator inside a macro argument was read by the preprocessor as
// a character literal's opening quote: EQ(0x0001'CFA1, x) swallowed the
// closing parenthesis (llvm APIntTest, LEB128Test, UnicodeTest).
#include <cstdio>
#define EQ(a, b) ((a) == (b))
#define STR2(x) #x
#define STR(x) STR2(x)
#define PICK(a, b, c) (c)
#define INNER(x, y) EQ(x, y)
#define OUTER(x, y) INNER(x, y)
#define MILLION 1'000'000
int main()
{
  int ok = EQ(0x0001'CFA1, 0x1CFA1) + EQ(1'000'000, 1000000) +
           EQ(0x80000000'00000000ul,
              0x8000000000000000ul) +
           EQ(0b1010'0101, 0xa5) + EQ(1'2.5'0, 12.50) +
           OUTER(0xFFFF'FFFF, 0xFFFFFFFF) + EQ(MILLION, 1000000);
  // character literals next to them stay literals
  char c = PICK(1'0, ',', 'x');
  char d = PICK(u8'(', L')', ')');
  const char *s = STR(0xFFFF'FFFF);
  std::printf("%d %c %c %s\n", ok, c, d, s);
  return ok == 7 ? 0 : 1;
}
