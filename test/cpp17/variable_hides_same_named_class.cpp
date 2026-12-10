// A variable or function hides a class of the same name in the same scope,
// even when the class is declared later (gcc tree-core.h builtin_info[]
// and tree-loop-distribution.cc's struct builtin_info; also the stat idiom).
#include <stdio.h>
struct bit { int decl; bool implicit_p; };
extern bit binfo[4];
inline int get(int k) { if (!binfo[k].implicit_p) return -1; return binfo[k].decl; }
struct binfo { int x; };
bit binfo[4] = {{1, true}, {2, false}, {3, true}, {4, true}};
struct st { int sz; }; static int st(const char *, struct st *b) { b->sz = 11; return 0; }
int main() { struct binfo b{7}; struct st s; int r = st("x", &s); printf("%d %d %d %d %d\n", get(0), get(1), b.x, r, s.sz); }
