/* tools/nodisx/ld -r test: in a thin archive in a thin archive; COMMON. */
static int tab[4] = {1, 2, 3, 4};
int common_thing;
int lib_only(void);
int helper(int x) { return tab[x & 3] + x + common_thing + lib_only(); }
int weakfn(void) { return 42; }
