// Copy-initialization from an xvalue of a class with an implicit move
// constructor moves: `label b = std::move (a);` (libstdc++ sort's
// `__val = std::move (*__i)`, gcc text-art/ruler.cc) called the implicit
// copy, which copied a member whose copy constructor is deleted.
#include <utility>
#include <stdio.h>
struct styled { int *p; styled (int v) : p (new int (v)) {} styled (styled &&o) : p (o.p) { o.p = nullptr; } styled (const styled &) = delete; ~styled () { delete p; } };
struct label { int r; styled text; label (int r_, styled t) : r (r_), text (std::move (t)) {} };
int main () { label a (1, styled (5)); label b = std::move (a); label c (std::move (b)); printf ("%d %d %d\n", *c.text.p, a.text.p == nullptr, b.text.p == nullptr); return 0; }
