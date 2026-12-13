---
title: "C: `&*fp` on a function pointer took the address of the variable fp"
status: done
owner: claude-dupwt
area: c-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. A unary * on a function pointer is a no-op (the designator decays back), and the parser returned the operand node itself, so a following & took the address of the pointer VARIABLE. libstdc++'s std::forward<void(&)(int)> lowers to '*(void (*)(int))&((*__t))', so std::thread(w, 7), std::invoke(w, 1) and tuple<void(*)(int), int>(w, 7) called a stack address (SIGSEGV). The no-op dereference is now marked (CDerefNoop) and & over it yields the pointer, C11 6.5.3.2p3. Test test/cpp17/uint128_name_value_pack_arg_and_forwarded_function_ref.cpp."
---
