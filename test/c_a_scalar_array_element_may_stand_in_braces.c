/* C11 6.7.9p11: a scalar's initializer may stand in braces. As an array
   element, `int a[2] = {{1}, {2}}` and `(int [1]){{7}}` (what the C++ front
   end writes for `{{7}}`) were "expected C expression"; a file-scope
   `int g[3] = {{1}, {2}, 3}` was silently all zeros, and an unsized one
   sized by its top-level groups. 42 when every value is right. */
int g[3] = {{1}, {2}, 3};
int u[] = {{1}, {{2}}, 3,};
double d[2] = {{1.5}, {-2.5}};
float f[] = {{0.25f}, 4};
const char *names[] = {{"a"}, {"bc"}};
int main(void)
{
  int a[2] = {{1}, {2}};
  static int s[2] = {{5}, {6}};
  int b[] = {{1,}, {{2}}, 3};
  int *p = (int [1]){{7}};
  const char *loc[] = {{"x"}, "yz"};
  int bad = 0;
  if (g[0] != 1 || g[1] != 2 || g[2] != 3) bad |= 1;
  if (sizeof(u) != 3 * sizeof(int) || u[1] != 2 || u[2] != 3) bad |= 2;
  if (d[0] != 1.5 || d[1] != -2.5 || sizeof(f) != 2 * sizeof(float) || f[0] != 0.25f || f[1] != 4) bad |= 4;
  if (names[1][1] != 'c' || loc[0][0] != 'x' || loc[1][1] != 'z') bad |= 8;
  if (a[0] != 1 || a[1] != 2 || s[0] != 5 || s[1] != 6) bad |= 16;
  if (sizeof(b) != 3 * sizeof(int) || b[0] + b[1] + b[2] != 6 || *p != 7) bad |= 32;
  return bad ? 100 + bad : 42;
}
