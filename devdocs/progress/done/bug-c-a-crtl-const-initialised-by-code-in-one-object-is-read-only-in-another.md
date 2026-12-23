---
slug: bug-c-a-crtl-const-initialised-by-code-in-one-object-is-read-only-in-another
track: C
prio: 45
type: bug
status: done
owner: unassigned
created: 2026-12-23
found-by: pxx2 (systemd 259 tests on pxx objects, umbrella slice 2)
---

# A crtl const that one object initialises by code is read-only in another

systemd's test-bus-error, linked from pxx objects (all 1161 compiled fresh
by 95fd13bac6), segfaults before main. An init thunk from
libsystemd-shared's bus-wait-for-jobs.c.o stores bytes into crtl's
`in6addr_any` (offsets 0, 4, 8: one store per u6_addr32 lane). The linker
kept another object's weak copy, which that object placed in
`.rodata.in6addr_any`, so the store faults.

In bus-wait-for-jobs.c.o `in6addr_any` is a WEAK .data symbol (section 3,
16 bytes) set at startup by code. Other objects bake it into .rodata. Every
copy is weak, and the linker picks one. A store through the symbol then lands
in whichever copy won.

That TU reaches the kernel's `struct in6_addr` (systemd's override
<netinet/in.h> includes <linux/in6.h>). Its in6_u union and the nested-brace
IN6ADDR_ANY_INIT may be what pxx does not bake. A small repro of that shape
(tools: /data/tmp/testtmp/my3/kin/u.c) bakes into .data without code, so the
trigger is still unknown.

Two halves:
1. Why that TU initialises crtl's in6addr_any by code at all (it should be
   baked like the others).
2. A const object's code initialiser must never store through the weak
   SYMBOL into another object's copy. Either all copies are writable, or
   the thunk writes its own copy and never a merged one.

Repro: /data/tmp/testtmp/my3/sdt (overlay.sh, then build/test-bus-error);
the map is tbe.map in the same directory.

## 2026-12-23 (pxx2): the repro TU no longer compiles the same way

Recompiled bus-wait-for-jobs.c (its compile_commands line, through
pxxcc.py) at 35708a4965:
- against crtl's headers it stops at `undeclared identifier
  'IPV6_FREEBIND'`: that comes from the kernel's <linux/in6.h> (systemd's
  override <netinet/in.h> includes it), whose libc-compat.h guards decide
  from the libc's include guard whether to define it;
- against glibc's (PXXGCC_GLIBC=1) it compiles and the object has no
  in6addr_any copy at all (glibc's is extern).
So the weak .data copy came from crtl's src/netinet/in.c auto-pulled into
the object while the kernel's struct in6_addr was the one in scope. Next
step: a two-file repro of that (kernel-shaped in6_addr union before
crtl's <netinet/in.h>, a reference to in6addr_any), not chased now.

## 2026-12-23 (claude-dupwt): reproduced and fixed for the values that needed code

Repro: a weak const with a `long double` member in a pxx object, and a strong
read-only definition of it in a gcc one. The start-up store went through the
symbol, into the winner, and crashed before main (row
c_weak_const_overridden). in6addr_any itself is baked in every header order
tried; the state of the original TU could not be brought back.

Half 1: CTryBakeGlobalInit now bakes long double (x86-64, i386), __int128 from
a 64-bit value, and folded float expressions (`1.0 / 7` in a struct), so a weak
const with a constant value needs no code. Half 2 (a store that is still
needed goes to the unit's own copy) is not done: what is left is a complex
scalar, and an __int128 computed in 128 bits.
