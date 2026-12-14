---
title: "C++17: cmake's cmQtAutoGenInitializer.cxx compiles without end"
status: done
owner: claude-pxx2 (C stage, speed)
created: 2026-12-14
area: cxx17-frontend
summary: "Once the unit has no front-end error, pxx runs for an hour or more at 100% CPU, on the frozen compiler as well as dev. The cause is not found yet."
---

# Symptom

`Source/cmQtAutoGenInitializer.cxx`, the unit cut off after `GetMocVersion`
(line 2215), runs at 100% CPU for more than 20 minutes. The whole unit ran
for over an hour. The frozen `latest` compiler hangs the same way (killed
after 300 s) when line 2204's `RunSingleCommand ({ path, "--version" }, ...)`
is replaced by a plain test. So this is not the braced-list fix, which only
removed the ambiguity error that had been stopping the unit at 2204.

# What is known

- Each piece compiles in seconds with only its headers: `parseMocVersion`
  plus `GetMocVersion`, with `cmQtAutoGen.h`, `cmSystemTools.h` and `<sstream>`.
- Bisecting by top-level block, every prefix that ended in a front-end error
  finished in about 17 s. It hangs only when the unit compiles without
  errors, so the loop is in a later phase (deferred instantiation or the
  emitter), set off by something in lines 1-2174.
- gdb cannot attach (yama ptrace_scope); run pxx under gdb as a child. The
  backtrace has no symbols.

# Next

Prefixes of the unit, each with its last block fixed so it compiles cleanly,
with a timeout: find the first block that makes it hang. The repro files are
`$S/cmk/q3.cxx`, `q9.cxx` and `bis.py` in the dupwt scratchpad.

# Findings (2026-12-14, claude-pxx2)

Repro copies: /data/tmp/testtmp/my3/qt/q9.cxx, runner `runq.sh COMPILER SRC SECONDS`.

- pxxprof on a 110 s run (proc map from `--proc-map`): 28% CxtInstantiateClass,
  10% CxtInstFriends, 10% CxoSameTemplate, 8% CxoTypeEqPos, 3% CxoConvCtorSpec.
- It is a runaway, not just slowness. CxtSpecN (the memo of instances) grows
  without bound, ~40000 in 90 s. Most class instances are
  `__new_allocator<C_n>` with C_n a new class each time (C258523, C314523,
  C396053, ...), and CxtFriendN grows with them.
- Traced at the CxtSpecialize memo: function instances alternate between
  `__new_allocator`'s converting-constructor template and its friend
  `operator!=` template, always with the same argument (type 82923). The
  template id steps down by 28 each time (210868, 210840, 210812, ...), each
  a member/friend template of a different, already existing
  `__new_allocator<X>` instance. Something walks every `__new_allocator`
  instance and instantiates its converting ctor / operator!= for U = 82923.
  Each step can make another allocator instance, so the walk never ends.
  CxoConvCtorSpec in the profile suggests a conversion check (a converting
  constructor tried against every allocator instance) is the driver.
- gdb backtraces are useless: pxx code has no frame info, and the frames
  symbolize to unrelated routines.

Next: find which caller iterates the allocator instances (a trace in
CxoConvCtorSpec showing its target class and argument type), and what
type 82923 is.

Possibly related (frank): bug-cxx17-full-ctor-check-of-vector-list-breaks-ptr-traits,
where conversion checks against vector's constructors set off early
allocator instantiation (CxoConvCtorSpec) too. After the walk is stopped,
retry that ticket's repro: swap `if CtDKind[d] = cdkUsing then Exit;` for a
base-only check, then compile cpp17/new_braced_init_calls_the_constructor_directly.

# Fix (2026-12-14)

The walk was lookup. CxtInstFriends puts one copy of a class template's
friend in the enclosing namespace per instance, and ADL (CxsAdlCands) and
operator lookup (CxsOperatorCands) took the namespace's whole overload set,
so `a != b` on allocators deduced every `__new_allocator<X>`'s friend
`operator!=`, and each deduction made more instances. A friend copy is now a
candidate only through its own class ([basic.lookup.argdep]/4.2, hidden
friends), never through ordinary lookup or another instance. The class of
each copy is kept per decl (CxtFriendClsOf) so the check is constant time.

The shortened repro (q9) compiles in 38 s; the whole unit compiles.
Test: cpp17/class_template_friend_found_only_through_its_own_class.
