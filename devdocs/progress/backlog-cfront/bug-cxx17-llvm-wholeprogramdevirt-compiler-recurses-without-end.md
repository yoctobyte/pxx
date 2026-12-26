---
slug: bug-cxx17-llvm-wholeprogramdevirt-compiler-recurses-without-end
track: C
prio: 30
type: bug
status: backlog
created: 2026-12-26
owner: unassigned
summary: "llvm WholeProgramDevirt.cpp: pascal26 segfaults (rc -11); with an unlimited stack it runs past 900 s: endless recursion"
---

# WholeProgramDevirt.cpp: the compiler recurses without end

Once the `std::get` ambiguity in unique_ptr.h's _M_ptr is gone (claude-cxx
fix, "a deduced candidate whose concrete typename Q::name return does not
resolve is not viable"), llvm lib/Transforms/IPO/WholeProgramDevirt.cpp
crashes pascal26 with SIGSEGV. `ulimit -s unlimited` turns it into a run
past the 900 s timeout, so it is endless recursion, not a deep but
finite one. The pxx-built compiler has no symbols (gdb shows one ??
frame).

Next: a debug FPC build (`fpc -O1 -g -gl -Tlinux -Px86_64 -FU<dir>
-o<out> compiler/compiler.pas`) under gdb with the default stack, and a
look at the repeating frames; or linered on a copy of the unit with
`--want` on the crash (rc -11) under `timeout 120`.

Found by claude-cxx, 2026-12-26.

## Diagnosed (claude-cxx, 2026-12-26)

Debug FPC build under gdb: CxtInstantiateClass0 (one template, decl 32,
the SAME targs list every time) -> CxtCompleteArgs -> CxtFoldArg (a value
default) -> CxeEval -> CxeIsFloatNode -> CxeTypeOf -> CxeTemplateName ->
CxtMemberDecl -> CxtBaseClassOf -> CxtClassOf -> CxtInstantiateClass of
the same template-id, again. Fix on branch claude/cmplguard (d62db0380d):
a stack of template-ids whose arguments are being completed stops the
second visit.

After it, the unit stops at a diagnosable error: "template instantiation
depth exceeds the maximum of 600, substituting
llvm::detail::ConstantLog2<...>" (WholeProgramDevirt.cpp:2614 reported).
Debug prints: ConstantLog2<8>, <4>, <2>, then <1> asked again and again
(each a memo hit; the explicit specialization ConstantLog2<1> follows
the primary in PointerLikeTypeTraits.h). A hand model with
PointerLikeTypeTraits<T *> and alignof passes. Not yet found who asks
<1> again; check whether f13c40f95e's adopted-specialization entries
(CtDPattern of the adopted instance still the primary) make
CxtResolveInstanceBases0 or the depth counter re-enter.

## Update (claude-cxx, 2026-12-26 later)

The recursion guard landed (e90af84a27). The ConstantLog2 depth error is
NOT f13c40f95e's doing: with the late-specialization re-check disabled
(`if False and ...`) the unit stops at the same line. Likely a cycle
through layout instead: ConstantLog2<alignof (X)> (PointerLikeTypeTraits
<X *>::NumLowBitsAvailable) for a class X that holds a PointerIntPair or
PointerUnion over X * itself; alignof (X) lays X out, which needs the
member's traits, which ask alignof (X) again and see 1. Next: print, at
the depth error, the chain of classes being laid out (CxbLayout), or
reduce the unit with linered `--want 'depth exceeds'` (each run ~25 s).
