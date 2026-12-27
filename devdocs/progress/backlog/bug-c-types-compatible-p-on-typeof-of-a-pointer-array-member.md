# C: types_compatible_p(typeof(p->ptrs), struct T *[N]) answers 0

```c
struct lh;
struct b3 { unsigned size; struct lh *fixed[4]; struct lh *flex[]; };
struct b3 *b;
__builtin_types_compatible_p(typeof(b->fixed), struct lh *[4])    /* gcc 1, pxx 0 */
__builtin_types_compatible_p(typeof(&b->fixed[0]), struct lh **)  /* gcc 1, pxx 0 */
__builtin_types_compatible_p(typeof(b->flex), struct lh *[])      /* gcc 1, pxx 0 */
```

CParseOneTypeKey keys `typeof(b->fixed)` as `17:0::*1[4]` (base "pointer",
record none, depth 1) and the written `struct lh *[4]` as `5:108::*1[4]`:
the typeof arm for an ARRAY member of pointers takes the element's kind
(pointer) as the base, not the pointee record, and `&b->fixed[0]` keys the
same way (`17:0::*1` against `5:108::*2`).

Comparing two typeof()s of the same expression shape still works, and so does
Linux's `__is_array` (since the flexible array member keys as `T[]`). A
comparison against a written type does not: the kernel's
`__same_type(x, struct foo *)` checks on an element of such an array.

Seen while fixing `__must_be_array` for lib/rhashtable.c.
goal-compile-linux-tinyconfig
