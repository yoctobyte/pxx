// equal to g++: a std::string member initializer next to a string built in an
// out-of-line constructor; basic_string's _Alloc() default stays a construction
// (gcc opts-common.cc jobserver_info)
#include <string>
#include <stdio.h>
using std::string;
struct J { J (); string a = ""; string b = ""; int r = -1; int w = -1; bool ok = false; };
J::J () { string n = "--x="; if (r < 0) a = n + "y"; }
int main () { J j; printf ("%s|%s|%d %d %d\n", j.a.c_str (), j.b.c_str (), j.r, j.w, (int) j.ok); return 0; }
