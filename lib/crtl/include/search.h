/* SPDX-License-Identifier: Zlib */
/* C runtime: <search.h> (POSIX and GNU): hash table, balanced tree, linear
   search, doubly linked queue. */
#ifndef _CRTL_SEARCH_H
#define _CRTL_SEARCH_H
#include <stddef.h>

typedef struct entry { char *key; void *data; } ENTRY;
typedef enum { FIND, ENTER } ACTION;
typedef enum { preorder, postorder, endorder, leaf } VISIT;
struct hsearch_data { ENTRY *table; unsigned int size, filled; };
struct qelem { struct qelem *q_forw, *q_back; char q_data[1]; };

int hcreate(size_t nel);
ENTRY *hsearch(ENTRY item, ACTION action);
void hdestroy(void);
int hcreate_r(size_t nel, struct hsearch_data *tab);
int hsearch_r(ENTRY item, ACTION action, ENTRY **ret, struct hsearch_data *tab);
void hdestroy_r(struct hsearch_data *tab);

void *tsearch(const void *key, void **rootp, int (*cmp)(const void *, const void *));
void *tfind(const void *key, void *const *rootp, int (*cmp)(const void *, const void *));
void *tdelete(const void *key, void **rootp, int (*cmp)(const void *, const void *));
void twalk(const void *root, void (*action)(const void *node, VISIT which, int depth));
void twalk_r(const void *root, void (*action)(const void *node, VISIT which, void *closure), void *closure);
void tdestroy(void *root, void (*free_key)(void *key));

void *lfind(const void *key, const void *base, size_t *n, size_t width, int (*cmp)(const void *, const void *));
void *lsearch(const void *key, void *base, size_t *n, size_t width, int (*cmp)(const void *, const void *));

void insque(void *elem, void *prev);
void remque(void *elem);
#endif
