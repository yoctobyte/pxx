---
title: "C++17: the injected class name of a template with a template template parameter named another instance (gcc hash_map copy constructor)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: injected class name and template template parameters

`hash_table<Descriptor, Lazy = false, template<typename> class Allocator =
xcallocator>`: inside it, `const hash_table &` is the injected class name.
`CxtOwnArgs` built its arguments with the template template parameter as a
type argument (`CtTyTParam`), which substitution never mapped. The
instance's injected name therefore had a different argument key from
`hash_table<D>` written elsewhere (the default `xcallocator` filled in):
two instances for one type. `hash_map`'s copy constructor
`m_table (h.m_table, ...)` found no viable `hash_table` constructor
(hash-map.h:151; omp-oacc-neuter-broadcast.cc, diagnostic-path.cc).

The own argument is now a template argument (kind 3) naming the parameter.
`CxtSubstArgs` maps it to the template it is bound to.

Both files compile.

Test: `test/cpp17/template_template_param_injected_name.cpp` in the
`--cxx17` row.
