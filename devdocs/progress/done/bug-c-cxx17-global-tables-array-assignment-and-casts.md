---
title: "C++17: global tables built at run time by array assignment, and one cast per function pointer"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: insn-output.cc's tables

gcc insn-output.cc failed with "too many procedures" once its functions
were emitted (the #line fix). Three emitter problems, found while chasing
it:

- A global array whose initializer counted as non-constant was built in the
  init function as `vals = (T [N]){...};`. C has no array assignment, and
  pxx's C stage left the array garbage, silently. It is now built in a local
  and copied byte by byte (cpp17/global_array_dynamic_initializer; the old
  compiler printed garbage).
- Link-time constants counted as dynamic: `nullptr`, `&array[k]` of a global,
  and a global array decaying to its address. So `operand_data` and
  `insn_data` and a test table of predicates went down that broken path
  (cpp17/function_pointer_table_without_casts; the old compiler printed
  `0 1 1 0 1`).
- Every function-pointer conversion was written as a cast, a null constant
  and a function of the very type included. Those are now plain `0` and the
  plain name. pxx's C stage made a procedure type per cast; claude-pxx2
  interned those (CParseFnSigGroup) and raised MAX_CALLFIX.
