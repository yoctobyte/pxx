/* _Generic on a POINTER MEMBER (p->m, s.m) matches its pointee type,
   including const: i915 _param_print dispatches on params->x.
   bug-c-generic-on-a-pointer-member-matches-no-association.
   Expected output is gcc's. */
#include <stdio.h>
#include <stdbool.h>
struct prm { int *ip; const char *cp2; char *dmc_firmware_path; int enable_fbc; bool psr; unsigned int u; unsigned long ul; };
static void pb(const char *n, bool v) { printf("%s bool %d\n", n, v); }
static void pi(const char *n, int v) { printf("%s int %d\n", n, v); }
static void pu(const char *n, unsigned int v) { printf("%s uint %u\n", n, v); }
static void pul(const char *n, unsigned long v) { printf("%s ulong %lu\n", n, v); }
static void pc(const char *n, const char *v) { printf("%s charp %s\n", n, v ? v : "(null)"); }
static void pi2(const char *n, int *v) { printf("%s intp\n", n); }
static void pc2(const char *n, const char *v) { printf("%s constcharp %s\n", n, v); }
#define P(name, val) _Generic(val, bool : pb, int : pi, unsigned int : pu, unsigned long : pul, char * : pc, int * : pi2, const char * : pc2)(name, val)
int main(void) {
  char *loc = "L"; struct prm x = { 0, "c2", "fw.bin", 3, true, 4, 5 };
  const struct prm *params = &x;
  P("a", params->dmc_firmware_path); P("b", params->enable_fbc); P("c", params->psr);
  P("d", params->u); P("e", params->ul); P("f", x.ip); P("g", x.cp2); P("h", params->cp2); P("i", loc);
  return 0;
}
