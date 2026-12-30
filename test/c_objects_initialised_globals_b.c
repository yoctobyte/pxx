/* the initialised globals and constructors c_objects_initialised_globals_a.c reads */
int f(int k) { return k + 1; } int gi = 5; int *gp = &gi; int (*pf)(int) = f; const char *s = "hello"; const char *names[] = {"one", "two"}; int arr[3] = {1, 2, 3}; struct { int a; const char *p; } st = {1, "world"}; double dd = 2.5; long long ll = 1234567890123ll;
struct { int x, *y; struct { char c; const char *q; } z[2]; } deep = {9, &arr[1], {{'a', "p"}, {'b', "q"}}};
static int cr; __attribute__((constructor)) static void c1(void) { cr = cr * 10 + gi; } __attribute__((constructor)) static void c2(void) { cr = cr * 10 + 2; } int ctor(void) { return cr; }
