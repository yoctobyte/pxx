/* --redefine-syms=test/c_redefine_syms.syms --redefine-sym=helper=drv_helper:
   objcopy's exact-name rename, done by pxx on its own object. Rainyday's GPU
   drivers rename the FreeBSD kernel's malloc/printf family to bsd_* so the
   kernel's own definitions and its callers do not meet libc's. This object
   DEFINES malloc and CALLS printf; both become bsd_*. helper is a local and
   is renamed too, as objcopy does. Linked with c_redefine_syms_host.c, which
   uses crtl's real malloc and printf and supplies bsd_printf. */
int printf(const char *, ...);
static char pool[64];
static int used;
void *malloc(unsigned long n) { void *p = pool + used; used += (int)n; return p; }
static int helper(int x) { return x * 2; }
int drv_entry(int x)
{
  char *p = malloc(8);
  p[0] = 'k';
  printf("drv %d %c used=%d\n", helper(x), p[0], used);
  return used;
}
