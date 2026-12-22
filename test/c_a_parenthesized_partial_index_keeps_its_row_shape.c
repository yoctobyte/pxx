/* (m[i])[j] and ((c3)[a])[b]: a partial index of a multidim array closed
   by a parenthesis stepped the next subscript by one element and loaded
   (a segfault). bug-c-a-parenthesized-partial-index-of-a-multidim-array-loses-its-row-shape */
#include <stdio.h>
static char c3[2][3][4] = { {"x0","x1","x2"}, {"y0","y1","y2"} };
static int m[3][4] = { {1,2,3,4}, {5,6,7,8}, {9,10,11,12} };
char *p3 (int a, int b) { return ((char *) (((c3)[a])[b])); }
int g1 (int i, int j) { return (m[i])[j]; }
int g2 (int i, int j) { return ((m)[i])[j]; }
char g3 (int a, int b, int c) { return ((c3[a])[b])[c]; }
int main (void) {
  printf ("%s %d %d %c\n", p3 (1, 1), g1 (2, 1), g2 (1, 3), g3 (1, 2, 1));
  return 0;
}
