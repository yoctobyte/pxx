#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <search.h>
#include <error.h>
#include <iso646.h>
#include <stdnoreturn.h>
#include <stdckdint.h>
#include <nl_types.h>
#include <tar.h>
#include <cpio.h>
#include <wait.h>
#include <sys/errno.h>
#include <sys/signal.h>
#include <sys/poll.h>
#include <sys/unistd.h>
#include <sys/termios.h>
#include <sys/fcntl.h>
/* <search.h>, <error.h>, <stdckdint.h> and the small ones; compared with glibc */
static int ci(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static long hash; static int seen, deep;
static void visit(const void *n, VISIT w, int d) { if (w == postorder or w == leaf) { hash = (hash * 31 + **(int *const *)n) % 1000003; seen++; } if (d > deep) deep = d; }
static void visit_r(const void *n, VISIT w, void *u) { if (w == leaf or w == postorder) *(long *)u += **(int *const *)n; }
static int freed; static void fk(void *k) { freed += *(int *)k; }
static void name(void) { fputs("me: ", stderr); }
static noreturn void bye(void) { error(3, ENOENT, "last %s", "one"); abort(); }
int main(int argc, char **argv) {
  static int v[1000]; void *root = 0, *p; int i, k; long sum = 0; struct hsearch_data ht; ENTRY e, *r; char key[100][8]; size_t n;
  setvbuf(stderr, 0, _IONBF, 0); dup2(1, 2); program_invocation_name = "prog";
  for (i = 0; i < 1000; i++) { v[i] = i * 7919 % 1000; p = tsearch(&v[i], &root, ci); if (**(int **)p != v[i]) puts("bad"); }
  k = 500; printf("%d %d\n", **(int **)tfind(&k, &root, ci), *(int **)tsearch(&k, &root, ci) != &k); k = 5000; printf("%d\n", tfind(&k, &root, ci) == 0);
  twalk(root, visit); printf("%ld %d %d\n", hash, seen, deep >= 9 and deep < 20);
  for (i = 0; i < 1000; i += 1) if (i % 3) { k = i; if (!tdelete(&k, &root, ci)) puts("bad"); } k = 1; printf("%d\n", tdelete(&k, &root, ci) == 0);
  hash = seen = 0; twalk(root, visit); twalk_r(root, visit_r, &sum); printf("%ld %d %ld\n", hash, seen, sum); tdestroy(root, fk); printf("%d\n", freed);
  memset(&ht, 0, sizeof ht); printf("%d\n", hcreate_r(200, &ht)); for (i = 0; i < 100; i++) { sprintf(key[i], "k%d", i * i); e.key = key[i]; e.data = &v[i]; if (!hsearch_r(e, ENTER, &r, &ht) or r->data != &v[i]) puts("bad"); }
  e.key = "k81"; e.data = 0; printf("%d ", hsearch_r(e, FIND, &r, &ht)); printf("%d\n", (int)((int *)r->data - v)); printf("%d ", hsearch_r(e, ENTER, &r, &ht)); printf("%d\n", r->data == &v[9]); e.key = "zz"; errno = 0; printf("%d ", hsearch_r(e, FIND, &r, &ht)); printf("%d %d\n", r == 0, errno == ESRCH); hdestroy_r(&ht);
  hcreate(5); e.key = "a"; e.data = "A"; hsearch(e, ENTER); e.data = 0; printf("%s\n", (char *)hsearch(e, FIND)->data); hdestroy();
  int ar[6] = { 4, 2, 9 }; n = 3; k = 2; printf("%d ", (int)((int *)lfind(&k, ar, &n, sizeof *ar, ci) - ar)); k = 7; printf("%d ", lfind(&k, ar, &n, sizeof *ar, ci) == 0); printf("%d ", (int)((int *)lsearch(&k, ar, &n, sizeof *ar, ci) - ar)); printf("%zu %d\n", n, ar[3]);
  struct qelem a, b, c; insque(&a, 0); insque(&b, &a); insque(&c, &a); printf("%d %d %d\n", a.q_forw == &c, c.q_forw == &b, b.q_back == &c); remque(&c); printf("%d %d %d\n", a.q_forw == &b, b.q_back == &a, b.q_forw == 0);
  int o; unsigned char uc; long long ll; printf("%d ", ckd_add(&o, 2147483647, 1)); printf("%d ", o); printf("%d ", ckd_mul(&uc, 16, 15)); printf("%d ", uc); printf("%d ", ckd_sub(&ll, 0u, 1u)); printf("%lld ", ll); printf("%d\n", ckd_mul(&ll, 1ll << 62, 2));
  errno = 0; nl_catd cat = catopen("nothing", NL_CAT_LOCALE); printf("%d %d %s\n", cat == (nl_catd)-1, errno, catgets(cat, NL_SETD, 1, "dflt")); printf("%s%d %o %c %d %d\n", TMAGIC, TMAGLEN, C_ISREG | C_IRUSR, DIRTYPE, WEXITSTATUS(0x300), not (6 bitand 1) xor 1);
  fflush(stdout); error(0, 0, "plain %d", 1); error(0, EACCES, "file %s", "x"); error_at_line(0, 0, "f.c", 12, "at"); error_at_line(0, ENOENT, 0, 12, "no file"); error_one_per_line = 1; error_at_line(0, 0, "g.c", 1, "one"); error_at_line(0, 0, "g.c", 1, "two"); error_at_line(0, 0, "g.c", 2, "three"); printf("%u\n", error_message_count); error_print_progname = name; error(0, 0, "named"); fflush(stdout); bye(); }
