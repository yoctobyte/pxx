/* c_objects_initialised_globals_b.c defines them; tools/c_objects_cross.sh links the two */
#ifdef __clang__
extern int printf(const char *, ...);
#else
#include <stdio.h>
#endif
extern int (*pf)(int);
extern int gi;
extern int *gp; int f(int);
extern const char *s, *names[];
extern int arr[3];
extern struct { int a; const char *p; } st;
extern double dd;
extern long long ll; int ctor(void);
extern struct { int x, *y; struct { char c; const char *q; } z[2]; } deep;
int mine = 77; int *pm = &mine;
int main(void) {
  printf("%d %d %d\n", gi, *gp, f(3));
  printf("%d %d\n", pf == f, pf(3));
  printf("%s %s %s\n", s, names[0], names[1]);
  printf("%d %d %s\n", arr[0], arr[2], st.p);
  printf("%g %lld %d\n", dd, ll, ctor());
  printf("%d %d %c %s\n", deep.x, *deep.y, deep.z[1].c, deep.z[1].q);
  printf("%d %d\n", mine, *pm);
  return 0;
}
