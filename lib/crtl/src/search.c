/* SPDX-License-Identifier: Zlib */
/* C runtime: <search.h>. */
#include <search.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* ---- hash table: open addressing, at most `size` entries ----------------- */

int hcreate_r(size_t nel, struct hsearch_data *t)
{
  size_t n = 8;
  if (!t) { errno = EINVAL; return 0; }
  if (t->table) return 0;
  if (nel > 0x20000000) { errno = ENOMEM; return 0; }
  while (n < nel) n *= 2;
  t->table = calloc(n, sizeof(ENTRY));
  if (!t->table) return 0;
  t->size = (unsigned)n; t->filled = 0;
  return 1;
}

void hdestroy_r(struct hsearch_data *t)
{
  if (!t) { errno = EINVAL; return; }
  free(t->table);
  t->table = 0;
}

int hsearch_r(ENTRY item, ACTION action, ENTRY **ret, struct hsearch_data *t)
{
  unsigned h = 5381, i, k;
  const unsigned char *p;
  for (p = (const unsigned char *)item.key; *p; p++) h = h * 33 + *p;
  for (k = 0; k < t->size; k++) {
    i = (h + k) & (t->size - 1);
    if (!t->table[i].key) {
      if (action == FIND) break;
      t->table[i] = item;
      t->filled++;
      *ret = &t->table[i];
      return 1;
    }
    if (strcmp(t->table[i].key, item.key) == 0) { *ret = &t->table[i]; return 1; }
  }
  errno = action == FIND ? ESRCH : ENOMEM;
  *ret = 0;
  return 0;
}

static struct hsearch_data crtl_htab;
int hcreate(size_t nel) { return hcreate_r(nel, &crtl_htab); }
void hdestroy(void) { hdestroy_r(&crtl_htab); }
ENTRY *hsearch(ENTRY item, ACTION action)
{
  ENTRY *r;
  hsearch_r(item, action, &r, &crtl_htab);
  return r;
}

/* ---- tree: an AVL tree; the key comes first in a node, as POSIX wants ---- */

struct crtl_tnode { const void *key; struct crtl_tnode *l, *r; int h; };
typedef int (*crtl_cmp)(const void *, const void *);

static int th(struct crtl_tnode *n) { return n ? n->h : 0; }
static void tfix(struct crtl_tnode *n) { int a = th(n->l), b = th(n->r); n->h = (a > b ? a : b) + 1; }

static void trotl(struct crtl_tnode **pp)
{
  struct crtl_tnode *n = *pp, *r = n->r;
  n->r = r->l; r->l = n; tfix(n); tfix(r); *pp = r;
}

static void trotr(struct crtl_tnode **pp)
{
  struct crtl_tnode *n = *pp, *l = n->l;
  n->l = l->r; l->r = n; tfix(n); tfix(l); *pp = l;
}

static void tbal(struct crtl_tnode **pp)
{
  struct crtl_tnode *n = *pp;
  int d;
  if (!n) return;
  d = th(n->l) - th(n->r);
  if (d > 1) {
    if (th(n->l->l) < th(n->l->r)) trotl(&n->l);
    trotr(pp);
  } else if (d < -1) {
    if (th(n->r->r) < th(n->r->l)) trotr(&n->r);
    trotl(pp);
  } else tfix(n);
}

static struct crtl_tnode *tins(struct crtl_tnode **pp, const void *key, crtl_cmp cmp)
{
  struct crtl_tnode *n = *pp, *r;
  int c;
  if (!n) {
    n = malloc(sizeof *n);
    if (n) { n->key = key; n->l = n->r = 0; n->h = 1; *pp = n; }
    return n;
  }
  c = cmp(key, n->key);
  if (c == 0) return n;
  r = tins(c < 0 ? &n->l : &n->r, key, cmp);
  tbal(pp);
  return r;
}

void *tsearch(const void *key, void **rootp, crtl_cmp cmp)
{
  return rootp ? tins((struct crtl_tnode **)rootp, key, cmp) : 0;
}

void *tfind(const void *key, void *const *rootp, crtl_cmp cmp)
{
  struct crtl_tnode *n = rootp ? *rootp : 0;
  int c;
  while (n && (c = cmp(key, n->key)) != 0) n = c < 0 ? n->l : n->r;
  return n;
}

/* unlink the leftmost node of *pp */
static struct crtl_tnode *tmin(struct crtl_tnode **pp)
{
  struct crtl_tnode *n = *pp;
  if (!n->l) { *pp = n->r; return n; }
  n = tmin(&n->l);
  tbal(pp);
  return n;
}

/* the parent of the node that went, `up` for the root */
static void *tdel(struct crtl_tnode **pp, const void *key, crtl_cmp cmp, void *up)
{
  struct crtl_tnode *n = *pp, *m;
  void *r;
  int c;
  if (!n) return 0;
  c = cmp(key, n->key);
  if (c) {
    r = tdel(c < 0 ? &n->l : &n->r, key, cmp, n);
    tbal(pp);
    return r;
  }
  if (!n->l) *pp = n->r;
  else if (!n->r) *pp = n->l;
  else {
    m = tmin(&n->r);
    m->l = n->l; m->r = n->r;
    *pp = m;
    tbal(pp);
  }
  free(n);
  return up;
}

void *tdelete(const void *key, void **rootp, crtl_cmp cmp)
{
  return rootp ? tdel((struct crtl_tnode **)rootp, key, cmp, rootp) : 0;
}

static void twalk1(const struct crtl_tnode *n, void (*f)(const void *, VISIT, int), int d)
{
  if (!n->l && !n->r) { f(n, leaf, d); return; }
  f(n, preorder, d);
  if (n->l) twalk1(n->l, f, d + 1);
  f(n, postorder, d);
  if (n->r) twalk1(n->r, f, d + 1);
  f(n, endorder, d);
}

void twalk(const void *root, void (*f)(const void *, VISIT, int))
{
  if (root && f) twalk1(root, f, 0);
}

static void twalk2(const struct crtl_tnode *n, void (*f)(const void *, VISIT, void *), void *u)
{
  if (!n->l && !n->r) { f(n, leaf, u); return; }
  f(n, preorder, u);
  if (n->l) twalk2(n->l, f, u);
  f(n, postorder, u);
  if (n->r) twalk2(n->r, f, u);
  f(n, endorder, u);
}

void twalk_r(const void *root, void (*f)(const void *, VISIT, void *), void *u)
{
  if (root && f) twalk2(root, f, u);
}

void tdestroy(void *root, void (*free_key)(void *))
{
  struct crtl_tnode *n = root;
  if (!n) return;
  tdestroy(n->l, free_key);
  tdestroy(n->r, free_key);
  free_key((void *)n->key);
  free(n);
}

/* ---- linear search and queue --------------------------------------------- */

void *lfind(const void *key, const void *base, size_t *n, size_t width, crtl_cmp cmp)
{
  const char *p = base;
  size_t i;
  for (i = 0; i < *n; i++, p += width)
    if (cmp(key, p) == 0) return (void *)p;
  return 0;
}

void *lsearch(const void *key, void *base, size_t *n, size_t width, crtl_cmp cmp)
{
  void *r = lfind(key, base, n, width, cmp);
  if (!r) r = memcpy((char *)base + (*n)++ * width, key, width);
  return r;
}

void insque(void *elem, void *prev)
{
  struct qelem *e = elem, *p = prev;
  if (!p) { e->q_forw = e->q_back = 0; return; }
  e->q_forw = p->q_forw; e->q_back = p;
  if (p->q_forw) p->q_forw->q_back = e;
  p->q_forw = e;
}

void remque(void *elem)
{
  struct qelem *e = elem;
  if (e->q_forw) e->q_forw->q_back = e->q_back;
  if (e->q_back) e->q_back->q_forw = e->q_forw;
}
