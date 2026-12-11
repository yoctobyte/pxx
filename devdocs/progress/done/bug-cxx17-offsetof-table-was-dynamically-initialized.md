---
slug: bug-cxx17-offsetof-table-was-dynamically-initialized
title: "A static table using offsetof was initialized at run time, after objects that read it"
track: C++
prio: 99
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. CxgIsCConst did not accept the address of a member of a null pointer constant (offsetof as &((T *) 0)->m), so a namespace-scope const array using it was dynamically initialized. g++ constant-initializes it. gcc's rtx_code_size (RTX_HDR_SIZE is offsetof (struct rtx_def, u)) was then filled in rtl.o's init function, after cselib.o's static `pool_allocator value_pool (\"value\", RTX_CODE_SIZE (VALUE))` had read 0: the pool fell back to 8-byte elements, consecutive VALUE rtxes overlapped, and pxx-built cc1 crashed in DSE (cselib_subst_to_values) at -O1/-O2 on any function with a call. Found by a hardware watchpoint on the corrupted VALUE (object bisection with g++ objects was misled by ABI mismatches). With the fix, a1-a5.c and hello.c at -O1 and -O2 are byte-identical to the system cc1 (-fno-pie). Test test/cpp17/offsetof_table_is_constant_initialized.cpp (old: 0 0 16, g++ and new: 16 20 16)."
---
