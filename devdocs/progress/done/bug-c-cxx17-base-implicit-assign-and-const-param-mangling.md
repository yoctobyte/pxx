---
title: "C++17: Base::operator=(x) of an implicit assignment; a parameter's top-level const was mangled"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: std::list (e2e list_deque)

- `_List_node_header::_M_init()` calls `_List_size::operator=(_List_size())`.
  `_List_size` declares no `operator=`, so the qualified name was "not
  declared". `CxsCall` now rewrites `Base::operator=(x)` (Base declaring
  none, a single argument, inside a member) into the built-in assignment
  `static_cast<Base &>(*this) = x`.
- `_List_node_base::_M_hook(_List_node_base* const __position)` was
  mangled `..._M_hookEKPS0_`. A parameter's top-level cv isn't part of
  the function type ([dcl.fct]/5), and libstdc++.so exports
  `..._M_hookEPS0_`, so the program failed at load time with "undefined
  symbol". `CxbTypeList`, used only for parameter lists, now drops it.

The e2e list_deque case now compiles and prints the same as g++.

Test: `test/cpp17/base_implicit_assign_and_const_param_mangling.cpp` in
the `--cxx17` row.
