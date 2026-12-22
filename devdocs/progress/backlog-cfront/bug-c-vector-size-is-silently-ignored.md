---
title: "C: __attribute__ ((vector_size (N))) is silently ignored, wrong results without a diagnostic"
status: open
area: c-frontend
created: 2026-12-22
---

```c
typedef char v16qi __attribute__ ((__vector_size__ (16)));
int main (void) { v16qi a = {1,2,3}; v16qi c = a == a; return sizeof c; }  /* gcc 16, pxx 1 */
```

pxx has no vector types; v16qi is a plain char. At least an error is
needed where such a type is USED (not at the typedef: gcc's own intrinsic
headers define many). Check the C++ front end as well. Then the types
themselves (element-wise operators, subscripts, initializers,
__builtin_ia32_*), which libcpp/lex.cc's SSE line search and the system
<emmintrin.h> need.
