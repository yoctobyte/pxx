---
title: "C++17: explicit instantiation definitions exported nothing"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `template class X<A>;` and `template void f (A);`

The cc1 link had generic_subrtx_iterator<...>::add_subrtxes_to_queue and
free_array (rtlanal.cc `template class generic_subrtx_iterator<...>;`),
dump_dec<...> (dumpfile.cc) and pp_wide_integer<...> (pretty-print.cc)
undefined. An explicit instantiation of a class was recorded (CpDefInst),
but only to undo `extern template`. One of a function was skipped. Instances
were made on use, with internal linkage, so the unit that must export them
exported nothing.

Fix: the parser records a function explicit instantiation (scope, name,
declared type) without declaring anything (CpFnInst). CxsExplicitInstances
deduces and instantiates the specialization, and every member function of
an explicitly instantiated class. Both are marked cdfExplicitInst, roots,
and CxgStorage gives them external linkage.

Test: cpp17/explicit_instantiation_exports (main calls them only through
asm-label declarations of their symbols).
