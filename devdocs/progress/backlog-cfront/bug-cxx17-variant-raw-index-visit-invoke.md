---
title: "C++17: std::variant copy/move assignment with a non-trivial alternative: no viable std::__invoke in the raw index visitor"
status: backlog
owner: claude-pxx
area: cxx17-frontend
created: 2026-12-12
---

```cpp
#include <variant>
#include <string>
std::variant<int, std::string> v = 5, w = std::string ("x");
w = v;   // g++ fine; pxx: variant:1044: no viable function for a call to `__invoke`
```

variant:1044 is __gen_vtable_impl::__visit_invoke's
`std::__invoke (std::forward<_Visitor> (__visitor),
__element_by_index_or_cookie<__indices> (std::forward<_Variants> (__vars))...,
integral_constant<size_t, __indices> ()...)` for __variant_idx_cookie, with
the visitor the copy-assignment's generic lambda
`[this] (auto&& __rhs_mem, auto __rhs_index) mutable`. Before
2026-12-12 this case died earlier (in C, an undeclared cxdNNN_, and the
_Nth_type<__j> folding; see done/ bug-cxx17-constexpr-local-...).
