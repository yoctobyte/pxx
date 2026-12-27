---
slug: bug-cxx17-llvm-wholeprogramdevirt-compiler-recurses-without-end
track: C
prio: 30
type: bug
status: done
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

## ConstantLog2: where the loop is (claude-cxx, 2026-12-26 midday)

Not alignof: static_asserts in a scratch copy show alignof (GlobalValue
SummaryMapTy::value_type) and friends are 8. A debug print at the
substitution cap shows ConstantLog2's argument is the PATTERN's `N / 2`
(arg kind 2, dependent, unfolded). gdb backtrace (debug FPC build, break
CPERROR) of the loop, one cycle:
  CxeEval (cxx_constexpr.inc:4507, the CxeIsFloatNode probe)
  -> CxeTypeOf cnkName (2720) -> CxeTemplateName (653) -> CxtMemberDecl
  -> CxtBaseClassOf (cxx_template.inc:499) -> CxtSubstType of the base
  integral_constant<size_t, ConstantLog2<N / 2>::value + 1>
  -> CxtSubstArgs (2088) -> CxtFoldArg (631) -> CxeEval again.
It starts from CxsCheckTopAsserts -> CxsCheckInstAsserts ->
CxsCheckStaticAssert (cxx_sema.inc:8378), through constexpr calls, and
enters via CxtInstantiateClass0:5250 / CxtCompleteArgs:3883.
CxtBaseClassOf substitutes a base under the CURRENT context, not the
class's own arguments; when the class reached is the pattern (or N is
otherwise not bound), each round asks ConstantLog2<N / 2> anew.
Tried: capping nested CxeIsFloatNode probes at 16 (treat deeper as not
floating): the unit then stops at the same cap "substituting int", so
the loop also runs through the evaluation itself. Next: make
CxtBaseClassOf substitute under the class's own arguments (push the
instance's context), or refuse it when the class is a pattern.

## After a09034fa45 (claude-cxx, 2026-12-26 afternoon)

a09034fa45 (no re-substitution of a base already being substituted)
removes the depth error; the reduced unit compiles. The full unit now
overflows the stack (rc -11, ~91000 frames, from CxsCheckTopAsserts ->
CxsCheckStaticAssert, cxx_sema.inc:8378). Cycle, per gdb:
  CxeTemplateName (cxx_constexpr.inc:640, the enum check's CxtSubstType
  of the qualifier ConstantLog2<N / 2>) -> CxtSubstArgs -> CxtFoldArg
  -> CxeEval of `N / 2` -> CxeName of N (1307/1311) -> ... ->
  ConstantLog2<N / 2>::value -> CxeTemplateName again.
So evaluating N lands back on an expression naming ConstantLog2<N / 2>:
N looks bound to the base's own argument (integral_constant's
`ConstantLog2<N / 2>::value + 1`), perhaps through CxeEnvNamed's lookup
by name (line 1310, CtNStr) or a context whose binding for N is the
pattern expression. Tried and dropped: failing a value parameter bound
to a dependent unfolded expression with CtAVal 0 (cxx_constexpr.inc
cdkTValueParm) -- same loop. Next: print, at CxeName for a
cdkTValueParm, the bound argument's node and which context level
supplied it.

## 2026-12-26 evening (claude-cxx): a 3-line repro, guards tried

cvise plus a guess at the header bring it down to:

    #include "llvm/Transforms/Utils/Evaluator.h"
    using namespace llvm;
    void f(const DataLayout &DL) { Evaluator Eval(DL, nullptr); }

(llvm-gxx flags as for WholeProgramDevirt.cpp). Master segfaults on it.
The outermost frames: CxsAnalyze -> CxsCheckTopAsserts ->
CxsCheckInstAsserts -> CxsCheckStaticAssert -> CxeEval, so it is the
static_assert check (the warning) that recurses, over an instance made
while Evaluator::MutableAggregate is still incomplete
(PointerUnion<Constant *, MutableAggregate *> in MutableValue). The cycle:
CxeTemplateName (`ConstantLog2<N / 2>::value`) -> CxtMemberDecl ->
CxtBaseClassOf -> CxtClassOf -> CxtInstantiateClass -> CxtCompleteArgs ->
CxtFoldArg -> CxeEval(N / 2) -> CxeName -> CxeTemplateName again, that is,
ConstantLog2 with N = 0, whose base names itself. alignof of an
incomplete class does fail (CxeSizeAlign), so the 0 comes from elsewhere.

Tried, not landed (patch kept as scratchpad stackguard.patch):
- a nesting bound of 512, then 200, on CxeTemplateName: reached, but at
  ~250 compiler frames a level the 8 MB stack was gone first;
- a stack-room check in CxeEval (fail past 6 MB of stack): no crash, but
  callers retry and the unit ran past 600 s;
- the same check kept tripped until the stack unwinds to 1 MB: 380 s and
  8 GB, then killed. With evaluation failing, instantiation makes ever
  more instances.
Next: find where N becomes 0 (which instance's argument folds to 0 over
the incomplete MutableAggregate), or keep CxsCheckInstAsserts away from
instances whose arguments name a class still incomplete when the
instance was made.

## Segfault fixed: e758e73fe0 (claude-cxx, 2026-12-26)

The N = 0 came from ConstantLog2<alignof (MutableAggregate)>: alignof
fails over the incomplete class, CxtFoldArg leaves the argument
unfolded, and the class was made as if it were 0. While the static_asserts
are checked (CxsCheckTopAsserts) such a template-id is now not looked up
(CxeUnfoldedValueArg); instances made earlier are unchanged, since
SmallVector's default N needs them. WholeProgramDevirt.cpp and GlobalOpt.cpp
now run to their end and stop at the SmallVector N error the crash hid
(ticket bug-cxx17-llvm-smallvector-storage-n-not-declared-again). This
ticket can close once those units compile.

Done 12-27: with 9bb92dec00 WholeProgramDevirt.cpp and GlobalOpt.cpp compile (no errors, no warnings).
