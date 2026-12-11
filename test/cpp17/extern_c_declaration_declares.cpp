// equal to g++: [dcl.link]/8, a declaration directly in an unbraced
// linkage-specification is treated as having `extern`: `extern "C" char
// x[];` declares x (pxx defined it in .bss, so a link by name could not
// fail). With an initializer it is still a definition; the braced form
// defines; the extern applies to that one declaration only.
#include <stdio.h>
extern "C" int ext_def = 5;          // a definition: has an initializer
extern "C" { int ext_brace; }        // braced: a definition
extern "C" int ext_decl;             // a declaration
int ext_decl = 7;                    // its definition
extern "C" void ext_fn ();
int after_fn;                        // a definition, not extern
extern "C" typedef int ext_td;
ext_td tdv = 3;
extern "C" char ext_arr[];
char ext_arr[] = "hi";
void ext_fn () { after_fn += 1; }
int main () {
  ext_fn ();
  ext_brace = 2;
  printf ("%d %d %d %d %d %s\n", ext_def, ext_brace, ext_decl, after_fn, tdv, ext_arr);
  return 0;
}
