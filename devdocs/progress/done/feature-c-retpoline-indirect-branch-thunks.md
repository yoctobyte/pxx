---
slug: feature-c-retpoline-indirect-branch-thunks
track: C
prio: 55
type: feature
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "gcc's -mindirect-branch=thunk-extern (Spectre v2 retpolines), asked by Rainyday"
---

# -mindirect-branch=thunk-extern

An x86-64 object (`-c`, `--emit-obj`) built with it calls
`__x86_indirect_thunk_r11` where it had `call r11`, and jumps to
`__x86_indirect_thunk_rax` for `goto *p`; both as direct branches with a PLT32
relocation. Those are the only two thunks it needs. `-mindirect-branch=keep`,
`-mindirect-branch-register`, `-fno-jump-tables` and `-mfunction-return=keep`
are accepted and change nothing: the target is always in a register and pxx
makes no jump tables. `thunk` and `thunk-inline` are refused, and so is the
flag for an executable, another target or -mcmodel=large.

Not through a thunk: pxx's own setjmp/longjmp (`jmp *%rcx`) and the runtime's
fault hook (`call *%rax`), which a hosted object carries. A file that defines
the thunks itself in file-scope asm does not link ("undefined reference");
define them in a separate .S as Linux and Rainyday do.

Test c_retpoline_indirect_branches with c_retpoline_thunks.S.
