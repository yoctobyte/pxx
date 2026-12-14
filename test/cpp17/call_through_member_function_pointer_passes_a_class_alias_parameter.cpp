// A call through a pointer to member function whose parameter is written
// as an alias of a class template specialization (std::string_view):
// the cast signature declared it as int, and the view arrived as garbage.
#include <stdio.h>
#include <string_view>
enum class Continue { No, Yes };
struct Common { Continue SetMode (std::string_view v) { printf ("size %d\n", (int) v.size ()); return v.size () == 2 ? Continue::Yes : Continue::No; }
                int g (int v) { return v + 1; } };
struct Extract : Common { int AllowSys = 0; };
int call1 (Continue (Extract::*m) (std::string_view)) { Extract r; return (int) (r.*m) ("ab"); }
int call2 (int (Extract::*m) (int)) { Extract r; return (r.*m) (5); }
int main () {
  Continue (Common::*m0) (std::string_view) = &Common::SetMode;
  Common c;
  printf ("%d %d %d\n", (int) (c.*m0) ("ab"), call1 (&Extract::SetMode), call2 (&Extract::g));
}
