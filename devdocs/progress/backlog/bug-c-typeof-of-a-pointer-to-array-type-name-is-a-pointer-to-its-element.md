# C: typeof of a pointer-to-array type name points at the element

`__typeof__(char (*)[5]) pa;` declares a pointer to `char`, not a pointer to
`char[5]`: `sizeof(*pa)` is 1 (gcc: 5). No diagnostic. Present before
2026-12-26 (the old compiler gives the same answer).

```c
#include <stdio.h>
__typeof__(char (*)[5]) pa;
int main(void){ printf("%d\n", (int)sizeof(*pa)); return 0; }
```

Related: `typeof(T *[N])` (an array of pointers) is refused by name since
c_typeof_array_type_name added `typeof(T [N])`; it read as one pointer.

Found while doing goal-compile-linux-tinyconfig (Linux's per-CPU
declarations use the `T [N]` form, which works).
