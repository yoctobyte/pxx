/* A pointer to an array, and a pointer to such a pointer, reached through every
   kind of declaration: variables, arrays of them, members, results, calls through
   function pointers, casts. Each read the wrong element or crashed in some form.
   bug-c-pointer-to-array-shapes-that-are-still-lost */
#include <stdio.h>
typedef int (*P4)[4]; typedef P4 *PP4; typedef char *NA[2];
int b[2][4] = {{1, 2, 3, 4}, {5, 6, 7, 8}}; P4 gp = b; NA nm[2] = {{"ab","cd"},{"ef","gh"}}; NA *gq = nm;
PP4 f1(void) { return &gp; } int (**f2(void))[4] { return &gp; } P4 f3(void) { return b; } NA *f4(void) { return nm; } NA **f5(void) { return &gq; } typedef int A4[4];
PP4 g1[2] = {&gp, &gp}; P4 g2[2] = {b, b + 1}; A4 **g3[2] = {&gp, &gp}; NA *g4[2] = {nm, nm + 1}; NA **g5[2] = {&gq, &gq}; NA *g6[2][2] = {{nm, nm}, {nm, nm + 1}};
int main(void) {
  { PP4 (*f)(void) = f1; printf("1 %d\n", (int)((*f())[1][2])); }
  { PP4 (*f)(void) = f1; printf("2 %d\n", (int)((int)sizeof **f())); }
  { NA *(*f)(void) = f4; printf("3 %d\n", (int)(*f()[1][1])); }
  { NA **(*f)(void) = f5; printf("4 %d\n", (int)(*(*f())[1][1])); }
  {  printf("5 %d\n", (int)(*f4()[1][1])); }
  {  printf("6 %d\n", (int)(*(*f5())[1][0])); }
  { NA *q = nm; printf("7 %d\n", (int)(*(*(q + 1))[1])); }
  { PP4 x[2] = {&gp, &gp}; printf("8 %d\n", (int)((*x[1])[1][3])); }
  { struct { PP4 x[2]; } s = {{&gp, &gp}}; printf("9 %d\n", (int)((*s.x[1])[1][3])); }
  { struct { PP4 x[2]; } s = {{&gp, &gp}}; printf("10 %d\n", (int)((int)sizeof **s.x[1])); }
  { struct { NA *x[2]; } s = {{nm, nm + 1}}; printf("11 %d\n", (int)(*(*s.x[1])[1])); }
  { NA *x[2] = {nm, nm + 1}; printf("12 %d\n", (int)(*(*x[1])[1])); }
  { PP4 x = &gp; x++; x--; printf("13 %d\n", (int)((*x)[1][1])); }
  { typedef NA *T; T t = nm; printf("14 %d\n", (int)(*t[1][1])); }
  { typedef NA **T; T t = &gq; printf("15 %d\n", (int)(*(*t)[1][1])); }
  { union { PP4 a; NA **b; } u; u.b = &gq; printf("16 %d\n", (int)(*(*u.b)[1][0])); }
  { static PP4 x = &gp; printf("17 %d\n", (int)((*x)[1][1])); }
  { PP4 x = (PP4)(void *)&gp; printf("18 %d\n", (int)((*x)[1][1])); }
  { void *v = &gp; printf("19 %d\n", (int)((*(PP4)v)[1][1])); }
  { void *v = &gp; printf("20 %d\n", (int)((*(int (**)[4])v)[1][1])); }
  { void *v = &gq; printf("21 %d\n", (int)(*(*(NA **)v)[1][1])); }
  { P4 x[2] = {b, b + 1}; printf("22 %d\n", (int)((*x[1])[1])); }
  { P4 x[2] = {b, b + 1}; printf("23 %d\n", (int)((int)sizeof *x[1])); }
  { P4 x[2] = {b, b + 1}; printf("24 %d\n", (int)(x[0][1][2])); }
  { PP4 x[2] = {&gp, &gp}; printf("25 %d\n", (int)((int)sizeof **x[1])); }
  { PP4 x[2][2] = {{&gp, &gp}, {&gp, &gp}}; printf("26 %d\n", (int)((*x[1][1])[1][3])); }
  { P4 x[2][2] = {{b, b}, {b, b + 1}}; printf("27 %d\n", (int)(x[1][1][0][3])); }
  {  printf("28 %d\n", (int)((*g1[1])[1][3])); }
  {  printf("29 %d\n", (int)(g2[1][0][2])); }
  {  printf("30 %d\n", (int)((*g3[1])[1][0])); }
  {  printf("31 %d\n", (int)(*(*g4[1])[1])); }
  {  printf("32 %d\n", (int)(*(*g5[1])[1][1])); }
  {  printf("33 %d\n", (int)(*(*g6[1][1])[1])); }
  {  printf("34 %d\n", (int)((int)sizeof **g1[0])); }
  {  printf("35 %d\n", (int)((int)sizeof *g4[0])); }
  {  printf("36 %d\n", (int)((int)sizeof **g5[0])); }
  {  printf("37 %d\n", (int)((int)sizeof g2[1][0])); }
  { struct { NA **x[2]; P4 y[2]; A4 **z[2]; } s = {{&gq, &gq}, {b, b + 1}, {&gp, &gp}}; printf("38 %d\n", (int)(*(*s.x[1])[1][0] + (*s.y[1])[2] * 1000 + (**s.z[1])[3] * 10000)); }
  { struct { PP4 x[2][2]; } s = {{{&gp, &gp}, {&gp, &gp}}}; printf("39 %d\n", (int)((*s.x[1][1])[1][3])); }
  { NA **x[2] = {&gq, &gq}; printf("40 %d\n", (int)(*(*x[1])[1][1])); }
  { A4 **(*f)(void) = (A4 **(*)(void))f1; printf("41 %d\n", (int)((*f())[1][3])); }
  { struct { PP4 (*f)(void); } s = {f1}; printf("42 %d\n", (int)((*s.f())[1][3])); }
  { struct { NA **(*f)(void); } s = {f5}, *p = &s; printf("43 %d\n", (int)(*(*p->f())[1][1])); }
  { PP4 (*f[1])(void) = {f1}; printf("44 %d\n", (int)((**f[0]())[3])); }
  { char **(*f)(char **) = 0; printf("45 %d\n", (int)(_Generic(f(0), char **: 1, char *: 2, default: 0))); }
  { void *v = nm; printf("46 %d\n", (int)(*(*((NA *)v + 1))[1])); }
  { void *v = nm; printf("47 %d\n", (int)((int)sizeof *(NA *)v)); }
  { const P4 x = b, y = b + 1; printf("48 %d\n", (int)((*y)[1] + x[1][1])); }
  { const P4 *x = &gp; printf("49 %d\n", (int)((*x)[1][1])); }
  { NA x, *y = nm; (void)x; printf("50 %d\n", (int)(*(*y)[1])); }
  { extern P4 gp; register P4 x = gp, y = x; printf("51 %d\n", (int)((*y)[3])); }
  { int i = 1; P4 x = b; printf("52 %d\n", (int)((i ? &x : &gp)[0][1][2])); }
  { long long **(*f)(void) = 0; printf("53 %d\n", (int)(_Generic(f(), long long **: 1, default: 0))); }
  return 0; }
