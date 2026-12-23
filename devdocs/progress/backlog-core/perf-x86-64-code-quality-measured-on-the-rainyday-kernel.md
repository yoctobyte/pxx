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

## 2026-12-23 progress (claude, sprint)

- switch: binary search, 4ef89a4fcb. getppid 2519 -> 1673 kernel
  instructions (gcc 571); rainyday-2 sees no need for a jump table now.
- #1 direct calls: 0ac8f7f876 (`addr32 call rel32` + PLT32), and 3ebdef6834
  (a slot only called carries no relocation). Kernel: 9,937 indirect slot
  calls -> 0; function addresses in .data 239 -> 9 (gcc 36). Pipe round
  trip 10.8 -> 9.5 us (gcc 5.9). Open, optional: the dropped slots' 8
  bytes each are still laid out in .data (zeroed).
- #3 materialised booleans: the `?:` condition now branches (15264c0e34).
  `if` conditions already did. Next in line: `(x & m) ==/!= 0` as one
  `test` (claude/testand).
- #7: a C void function no longer loads its Result slot (15264c0e34).
  `and $-16,%rsp` per non-leaf C body: left. The frame size is patched after
  the body, entry code that misaligns depends on it, and it costs one
  instruction per call-making function. Agreed with rainyday.
- #2/#4 (locals in memory, push/pop temporaries), #5 tail calls, #6 inlining:
  open. #2/#4 are the instruction-selector project (the 12-05 note in
  feature-opt-o3-register-pressure: a --regalloc on this accumulator
  selector made the kernel larger at -O2).
- 2026-12-23, f2d8d94362 (`test` for masks, ?: branching, void returns,
  empty arrays) measured by rainyday: pipe round trip unchanged within
  noise (gcc 9.49/7.41 us, pxx 14.04/14.41), image -20 KB, 14/14 units
  pass; pxxcases gcc/pxx fd_get 7.1/18.7 ns (was 26.5), cross-object call
  3.8/7.8, acct 9.0/23.4, tail call 8.6/27.9, ring copy 167/940. The
  remaining 2x is #2/#4. rainyday needs no more small ones.
- #5 tail calls, scoped with rainyday: only a register-only sibcall is
  wanted (<= 6 integer arguments, no stack arguments, no struct or float
  arguments, no local whose address escapes, same return class, caller not
  variadic). Their 8-argument syscall_run they will drop on their side; no
  stack-argument rewriting for them. Not small: x86-64 IR_CALL emission
  (ir_codegen.inc, ~2000 lines from `IR_CALL:`) sets arguments up
  interleaved with the call, and the epilogue (callee-saved restores,
  leave) would have to run between the argument setup and a `jmp`. Open.
