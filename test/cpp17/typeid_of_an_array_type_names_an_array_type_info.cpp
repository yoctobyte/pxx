// typeid of an array type is an __array_type_info, its name the array's
// mangling with the elements' cv dropped (an array's cv is its
// elements'): pxx stopped at "no type_info yet for this kind of thrown or
// caught type" (fmt format-test, through gtest's type names).
#include <cstdio>
#include <cstring>
#include <string>
#include <typeinfo>
int main () {
  const std::string a[2] = {"a", "b"};
  int b[3][4] = {};
  const volatile char c[5] = {};
  std::printf ("%s %s %s\n", typeid (a).name (), typeid (b).name (), typeid (c).name ());
  std::printf ("%d %d %d\n", (int) (typeid (a) == typeid (std::string[2])), (int) (typeid (b) == typeid (int[3][4])),
               (int) (typeid (b) == typeid (int[4][3])));
  try { throw b; } catch (int (*p)[4]) { std::printf ("caught %d\n", (int) (p == b)); }
}
