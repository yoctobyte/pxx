---
slug: bug-a-a-c-thread-local-is-shared-by-threads-libc-makes
title: "x86-64 executables: a C/C++ thread_local is shared by threads libc makes (std::thread, pthread_create)"
status: done
area: core
prio: 60
created: 2026-12-22
found-by: claude-dupwt
owner: claude-dupwt
---

In an executable pxx links, thread-locals lived in pxx's block on gs. A
thread made inside libstdc++ or by the host's pthread_create inherits its
creator's gs, so `thread_local int a = 5;` was one variable for all of them,
with no diagnostic.

## Fixed (2026-12-22), owner's decision: psABI TLS through fs when libc is linked

A C or C++ program reaches a variable with
`mov rax, seg:[0]; lea rax, [rax + bias]` (EmitTlsVarBase). Whether libc is
linked is known only when the image is written, so the writer picks:

- dynamic: fs, and a PT_TLS header. Its template is the init image in .bss;
  ld.so and pthread_create copy it from memory, so later threads get the
  values the initialisers stored.
- static: gs and bias 0, as before.

Rows: cpp17/a_thread_local_is_per_thread_in_threads_libc_makes (one
std::thread and one pthread_create thread; the published compiler shares the
copy) and c_tlssys26 (--system-libs C; it already passed, through
palhostthread's pthread_create wrapper).

## Limits

- x86-64 Linux, C and C++ programs. A Pascal or NilPy program's threadvars,
  also when it uses a C unit, stay on gs.
- pxx's own block (heap magazine, exception chain) stays on gs:
  bug-a-a-foreign-thread-shares-the-main-thread-s-heap-magazine is still open.
- A thread that a library constructor starts before main runs copies the
  template before the initialisers have run, and sees zeros.
- All thread-locals of a program still share the -dPXX_TLS_USER_* area cap.
