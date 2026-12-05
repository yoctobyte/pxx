---
slug: bug-a-i386-object-reads-an-imported-variable-pc-relatively-so-a-pie-refuses-it
track: A
prio: 40
type: bug
status: backlog
owner: unassigned
created: 2026-12-05
found-by: claude-dupwt (MicroPython v1.24.1 unix port, i386 objects by pxx --system-libs, linked by gcc -m32)
tags: [i386, emit-obj, pie, relocation]
summary: "An i386 --emit-obj object reaches a variable it IMPORTS from a shared library (glibc's stderr, optind, environ) PC-relatively: anchor register + disp32, R_386_PC32 against the symbol. GNU ld refuses that in a PIE: \"relocation R_386_PC32 against `stderr@@GLIBC_2.0': not supported\" (gcc -m32 links PIE by default). -no-pie links and runs (copy relocation). The i386 position-independence work covered this object's own .data/.bss, which are section-local; imported data was not in its census."
---

# i386 objects read imported variables PC-relatively; a PIE refuses it

Seen linking MicroPython's i386 port: main.o's `mp_stderr_print` path reads
glibc's `stderr`. Workaround in that build: LDFLAGS_EXTRA=-no-pie.

x86-64 has the same shape (R_X86_64_PC32 against imported data) and ld
accepts it in a PIE through a copy relocation; i386 ld does not.

## Shapes of a fix

gcc -m32 -fPIE reaches extern data through the GOT: `mov sym@GOT(%ebx), %eax`
(R_386_GOT32X) with ebx = GOT base from R_386_GOTPC, then the access through
eax. pxx's anchor is not the GOT base, so the site needs one more step:

1. `add r, _GLOBAL_OFFSET_TABLE_ + (here - anchor)` (R_386_GOTPC), then
   `mov r, [r + sym@GOT]` (R_386_GOT32X), then the original access through r.
   Two extra instructions at every imported-variable site, in every data
   emitter that takes the PC-relative arm (EmitGlobRef/EmitDataRef and the
   whole-instruction helpers).
2. A private pointer slot in .data per imported variable, initialised by an
   R_386_32 data relocation (allowed in a PIE: it becomes a dynamic
   relocation), and each text site loads the slot PC-relatively (local, so
   R_386_PC32 against .data is fine) and goes through it. One extra load per
   site, and the writer change is local to imports.

Option 2 keeps every existing PC-relative shape and changes only what an
import's displacement points at.

## Test

An object reading and writing `optind` and printing through `stderr`, linked
by `gcc -m32 -pie -Wl,-z,text`, run, compared with gcc -m32.
