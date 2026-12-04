/* An unsized outer dimension of a char table initialised with strings,
 * `char a[][4] = {"ab", "c"}`: each string fills one row. Counted as one leaf
 * it sized mksh's operator table one row and `$((6*7))` failed with
 * "unexpected '*'". Pointer tables (`char *t[][2]`) keep one leaf per string.
 * bug-c-an-unsized-char-table-of-strings-is-sized-one-row */
#include <stdio.h>
#include <string.h>
int i2[][2] = {{1,2},{3,4},{5,6}};
char s2[][4] = {"ab","c","d"};
char c2[][4] = {{'a','b'},{'c'},{'d'}};
static const char sc[][4] = {"ab","c","d", "xyz"};
const char *pt[][2] = {"a","b","c"};
char d2[][3] = {[2] = "hi", "yo"};
char cat2[][6] = {"ab" "cd", "e"};
unsigned char u3[][2][3] = {{"ab","c"},{"d"}};
static int t4main(void){ printf("%d %d %d %d %d %d %d %d\n",(int)sizeof i2,(int)sizeof s2,(int)sizeof c2,(int)sizeof sc,(int)(sizeof pt / sizeof pt[0]),(int)sizeof d2,(int)sizeof cat2,(int)sizeof u3);
 printf("%s %s %s %s|%s %s %s|%s %s %s|%s %s|%s\n", s2[0],s2[1],s2[2], sc[3], pt[0][0],pt[0][1],pt[1][0], d2[0],d2[2],d2[3], cat2[0],cat2[1], (char*)u3[1][0]); return 0; }

#include <stdint.h>
#define ord(c) ((unsigned int)(unsigned char)(c))
static const char opname[][4] = { "++", "--", "==", "!=", "=", "*", "+", "-", "" };
static const uint8_t oplen[] = { 2, 2, 2, 2, 1, 1, 1, 1, 0 };
static int tok(const char *cp){ int i, n0; unsigned int c = ord(*cp);
  for (i = 0; (n0 = ord(opname[i][0])); i++)
    if (c == n0 && strncmp(cp, opname[i], (size_t)oplen[i]) == 0) return i;
  return -1; }
int main(void){ t4main(); printf("%d %d %d %d %d\n", tok("*7"), tok("+3"), tok("--x"), tok("!=1"), tok("?")); 
 printf("%d %d %s\n", (int)sizeof opname, ord(opname[5][0]), opname[6]); return 0; }
