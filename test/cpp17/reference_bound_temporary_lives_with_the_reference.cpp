// A class temporary bound to a local reference lives as long as the
// reference ([class.temporary]/6). pxx destroyed it at the end of the
// declaration: gtest's StringStreamToString (`const std::string &str =
// ss->str ();`) read freed memory, and every --gtest_* flag longer than the
// short-string buffer was ignored. Destruction order is checked too, and a
// reference to a base of the temporary.
#include <sstream>
#include <string>
#include <stdio.h>
struct Noisy {
  int id;
  explicit Noisy (int i) : id (i) { printf ("ctor %d\n", id); }
  Noisy (const Noisy &o) : id (o.id + 100) { printf ("copy %d\n", id); }
  ~Noisy () { printf ("dtor %d\n", id); }
};
struct Base { virtual ~Base () { printf ("~Base\n"); } int b = 5; };
struct Derived : Base { std::string s = "derived-long-string-value"; ~Derived () { printf ("~Derived %s\n", s.c_str ()); } };
static Noisy MakeNoisy (int i) { return Noisy (i); }
static std::string Make (const char *s) { return std::string (s) + "-tail-beyond-sso"; }
struct H { std::string v; std::string get () const { return v; } };
int main () {
  {
    std::stringstream ss; ss << "a-long-stream-content-xyz";
    const std::string &r1 = ss.str ();
    const std::string &r2 = Make ("x");
    H h {"held-long-string-value-0123"};
    const std::string &r3 = h.get ();
    std::string &&r4 = Make ("y");
    std::string junk1 = Make ("overwrite-1"), junk2 = Make ("overwrite-2");
    printf ("[%s] [%s] [%s] [%s]\n", r1.c_str (), r2.c_str (), r3.c_str (), r4.c_str ());
  }
  {
    const Noisy &a = MakeNoisy (1);
    const Noisy &b = Noisy (2);
    printf ("in scope %d %d\n", a.id, b.id);
  }
  {
    const Base &rb = Derived ();
    printf ("base %d\n", rb.b);
  }
  printf ("end\n");
}
