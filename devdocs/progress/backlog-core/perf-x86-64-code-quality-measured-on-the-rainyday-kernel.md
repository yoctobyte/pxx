---
title: "x86-64 -O2 code quality, measured on Rainyday's kernel (their ticket 0158)"
status: open
area: codegen-x86-64
created: 2026-12-23
found-by: rainyday kernel session
---

The pxx-built Rainyday kernel's system calls take about twice gcc's time.
Reduced cases are in the Rainyday tree (tools/pxxcases/: cases.c, callee.c,
`run.sh [path-to-pascal26]` builds both at -O2 and times them; private
tree, read only, do not copy files from it). Per call, gcc vs pxx on
plexus under SCHED_IDLE (read the ratios): cross-object call 3.7/7.5 ns,
fd_get 6.1/20.9, acct 5.8/23.5, 8-argument tail call 5.3/22.4, ring copy
of 80 bytes 125/626.

What the disassembly shows (their order, most important first):

1. A call to another object's function goes through a pointer in .data
   (an R_X86_64_64 slot, then `call *slot(%rip)`), not `call rel32` with
   R_X86_64_PLT32. 9,839 of the kernel's 20,215 calls. Slower, and about
   9,800 writable code pointers in a kernel, each a hijack target.
2. Locals and parameters live in stack slots and are reloaded at each use,
   even in leaf loops (ring_copy keeps i, s, head and n in memory).
   See regalloc-revived (behind a flag).
3. Booleans are materialised: `f && (f->flags & X) ? 0 : f` becomes setne,
   movzb, a store and a reload, then test and branch.
4. Temporaries go through push/pop %rax (28,890 in the kernel against
   gcc's 188), plus redundant `mov %eax,%eax`.
5. No tail calls: an 8-argument forwarder re-stores its arguments and
   calls where gcc emits one jmp.
6. Small static functions are not inlined.
7. Every function does `and $-16,%rsp` (3,171 in the kernel). A void
   function ends by loading an uninitialised stack slot into %rax.

Also from rainyday-2: a dense switch was a linear compare chain (480-case
syscall dispatcher, up to 970 instructions before the work starts). Fixed
2026-12-23 with a binary search (perf-c-a-dense-switch-is-a-linear-compare-chain
in the commit; a jump table is still open).

The kernel build takes PXXOPT for measuring a pxx version; the Rainyday
sessions re-measure any version named to them.
