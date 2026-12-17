// A subscript chain over a multi-dimensional array, partially indexed: the
// emitter wrote each base in parentheses, and the C stage, which
// flattens only an unparenthesized chain, read a pointer from the table's
// bytes (llvm Process.cpp colorcodes, raw_ostream::changeColor).
#define COLOR(FGBG, CODE, BOLD) "\033[0;" BOLD FGBG CODE "m"

#define ALLCOLORS(FGBG, BRIGHT, BOLD) \
  {                           \
    COLOR(FGBG, "0", BOLD),   \
    COLOR(FGBG, "1", BOLD),   \
    COLOR(FGBG, "2", BOLD),   \
    COLOR(FGBG, "3", BOLD),   \
    COLOR(FGBG, "4", BOLD),   \
    COLOR(FGBG, "5", BOLD),   \
    COLOR(FGBG, "6", BOLD),   \
    COLOR(FGBG, "7", BOLD),   \
    COLOR(BRIGHT, "0", BOLD), \
    COLOR(BRIGHT, "1", BOLD), \
    COLOR(BRIGHT, "2", BOLD), \
    COLOR(BRIGHT, "3", BOLD), \
    COLOR(BRIGHT, "4", BOLD), \
    COLOR(BRIGHT, "5", BOLD), \
    COLOR(BRIGHT, "6", BOLD), \
    COLOR(BRIGHT, "7", BOLD), \
  }

//                           bg
//                           |  bold
//                           |  |
//                           |  |   codes
//                           |  |   |
//                           |  |   |
static const char colorcodes[2][2][16][11] = {
    { ALLCOLORS("3", "9", ""), ALLCOLORS("3", "9", "1;"),},
    { ALLCOLORS("4", "10", ""), ALLCOLORS("4", "10", "1;")}
};
#include <cstdio>
#include <cstring>
struct Process { static const char *OutputColor(char code, bool bold, bool bg); };
const char *Process::OutputColor(char code, bool bold, bool bg) { return colorcodes[bg ? 1 : 0][bold ? 1 : 0][code & 15]; }
enum Colors { BLACK = 0, RED, GREEN, YELLOW, BLUE, MAGENTA, CYAN, WHITE, SAVEDCOLOR };
int main() {
  const char *c = Process::OutputColor(static_cast<char>(YELLOW), false, false);
  std::printf("%zu\n", c ? std::strlen(c) : 0);
  for (int i = 0; i < 4; i++) { const char *s = Process::OutputColor((char)i, i & 1, i & 2); for (const char *p = s; *p; p++) std::printf("%02x", (unsigned char)*p); std::printf("\n"); }
  std::printf("%zu %zu\n", sizeof(colorcodes), sizeof(colorcodes[1][1][15]));
}
