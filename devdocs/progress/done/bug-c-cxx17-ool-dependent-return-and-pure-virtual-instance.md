---
title: "C++17: out-of-line member with a dependent-typename return type; a class template's pure virtual has nothing to instantiate"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: gcc's poly_int::is_constant (T *) and function_summary_base::is_ggc

1. **is_constant.** `template<...> template<typename T> typename
   if_lossless<T, C, bool>::type poly_int<N, C>::is_constant (T *)
   const` never matched its in-class declaration. `CpSameRedeclType` had
   no case for two `typename Q::name` types that are spelled alike but
   built separately (the member template's T belongs to a different
   parameter declaration on each side). So the in-class declaration was
   left undefined: "cannot instantiate is_constant: is_constant has no
   definition to instantiate" (print-rtl.cc, ira-costs.cc). Two such
   types now match when they have the same name and their qualifiers
   match, parameters being compared by position.
2. **is_ggc.** `virtual bool is_ggc () = 0;` in the class template
   function_summary_base<T>: instantiating the instance's pure virtual
   was an error ("has no definition"). It now has nothing to instantiate
   (6 census files). The instance's vtable and its virtual call are pxx's
   (workstream B, CxgVtExternal / the vptr call site).

Test: `test/cpp17/out_of_line_dependent_return_type.cpp` in the `--cxx17`
row. Part 2 gets its test with pxx's vtable fix.
