/* `(*t->pa)[1]` on a `char ***pa` member stepped ONE BYTE: the stride of a
   dereferenced member was the 1-byte default, so the pointer was read one
   byte in and the program crashed (the C++ frontend writes this for every
   indexed by-reference lambda capture). `(**p)[2]` on an `int ***` stepped
   2 bytes, through a local or a member. 42 when every value is right. */
struct C { char ***pa; int **pi2; int ***pi3; int *pi; };
static int streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
int main(void)
{
  const char *args[] = {"prog", "sc1", "-sc2"};
  char **argv = (char **)args;
  int v[3] = {10, 20, 30}; int *vp = v; int **vpp = &vp; int ***vppp = &vpp;
  int i = 2;
  struct C c = { &argv, &vp, &vpp, &i };
  struct C *t = &c;
  int bad = 0;
  if (!streq((*t->pa)[1], "sc1") || !streq((*t->pa)[*t->pi], "-sc2")) bad |= 1;
  if (!streq((*c.pa)[2], "-sc2") || !streq(((*(t)->pa))[(*(t)->pi)], "-sc2")) bad |= 2;
  if ((*t->pi2)[1] != 20 || (**t->pi3)[2] != 30 || (*(*t->pi3))[1] != 20) bad |= 4;
  if ((**vppp)[2] != 30 || (*vpp)[1] != 20) bad |= 8;
  if (*((*t->pi2) + 2) != 30 || (*t->pa)[2][1] != 's') bad |= 16;
  return bad ? 100 + bad : 42;
}
