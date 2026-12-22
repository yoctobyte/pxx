/* -mcmodel=large (GRUB x86_64-efi modules): every imported variable is reached
   through a private 8-byte slot (R_X86_64_64), never PC32. Built by pxx. */
struct pt { int a, b; };
extern int x;
extern int arr[];
extern struct pt pt;
extern char *name;
extern int maybe __attribute__((weak));
extern void g(void);
static int loc;
int f(void) { g(); loc++; return x + arr[2] + pt.b + loc; }
int *addr_x(void) { return &x; }
void set(int v) { x = v; arr[v] = 3; pt.a = v * 2; }
int name0(void) { return name[0]; }
int has_maybe(void) { return &maybe != 0; }
void (*fn(void))(void) { return g; }
