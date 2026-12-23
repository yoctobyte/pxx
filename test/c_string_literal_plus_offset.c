#include <stdio.h>
char b[] = { "braced" }; const char *o = "offset" + 3; const char *o2 = &"index"[2]; const char *o3 = ("paren"); const char *tb[] = { "one", "table" + 2, "x" "yz" + 1 };
int main (void) { char l[] = { "loc" }; printf ("%d %s %s %s %s %d %s\n", (int) sizeof b, b, o, o2, o3, (int) sizeof l, l); printf ("%s %s %s\n", tb[0], tb[1], tb[2]); return 0; }
