/* SPDX-License-Identifier: Zlib */
/* A call through the function pointer a call returned a pointer to:
   `(*get ())(args)` and `(*(*get ()))(args)` with `fn_t *get (void)`. pxx
   emitted the loads and no call at all: gcc's diagnostic-format-text.cc
   calls `(*diagnostic_text_starter (&m_context)) (*this, &diagnostic)`, and
   every gcc diagnostic printed nothing. Also `(q = f)(args)`, an assignment
   as the callee, which had no signature either. A callee pxx cannot type is
   now a compile error rather than a dropped call. Exit code 42 when all
   calls ran. */
typedef void (*fn_t) (int *, int);
static void add (int *acc, int v) { *acc += v; }
static void twice (int *acc, int v) { *acc += 2 * v; }
static fn_t g_cb = add;
static fn_t *get (void) { return &g_cb; }

struct ctx { int pad; fn_t starter; };
static struct ctx g_ctx = { 0, twice };
static fn_t *starter_of (struct ctx *c) { return &c->starter; }

static void (**get2 (void)) (int *, int) { return &g_cb; }

int main (void)
{
  int acc = 0;
  (*(*get ())) (&acc, 1);          /* 1 */
  (*get ()) (&acc, 2);             /* 3 */
  (*starter_of (&g_ctx)) (&acc, 4); /* 11 */
  (*get2 ()) (&acc, 5);            /* 16 */
  fn_t *p = get ();
  (*p) (&acc, 20);                 /* 36 */
  fn_t q = 0;
  (q = twice) (&acc, 2);           /* 40: an assignment as the callee */
  q (&acc, 1);                     /* 42: and the store happened */
  return acc;
}
