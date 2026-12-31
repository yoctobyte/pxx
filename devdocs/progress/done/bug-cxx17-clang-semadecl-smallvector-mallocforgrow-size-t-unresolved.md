# clang SemaDecl.cpp: SmallVectorBase<Size_T>::mallocForGrow not viable, Size_T left a conditional_t

Found 2026-12-28 by the clang census (census5g), still there at 853068e1cf.

    no viable function for mallocForGrow
    arguments (object llvm::SmallVectorTemplateBase<std::pair<clang::IdentifierInfo*, llvm::SetVector<...>>, 0>;
               void*, unsigned long, unsigned long, unsigned long)
    candidate void* llvm::SmallVectorBase<Size_T>::mallocForGrow(void*, size_t, size_t, size_t&)
              [with Size_T = std::conditional_t<...>]
    in T* SmallVectorTemplateBase<T, false>::mallocForGrow(size_t, size_t&)
    used by SmallVectorTemplateBase<T, false>::grow(size_t)

The element is MapVector's vector of Sema::WeakUndeclaredIdentifiers
(`MapVector<IdentifierInfo *, SetVector<WeakInfo, SmallVector<WeakInfo, 1>,
SmallDenseSet<WeakInfo, 2, WeakInfo::DenseMapInfoByAliasOnly>>>`). The base
SmallVectorBase<SmallVectorSizeType<T>> keeps Size_T an unresolved
`conditional_t<sizeof(T) < 4 && sizeof(void *) >= 8, uint64_t, uint32_t>`,
so the last parameter, `size_t &NewCapacity`, does not take the lvalue.

## Did NOT reproduce

- the real llvm MapVector/SetVector + clang/Sema/Weak.h, m[a].insert(WeakInfo())
- the real clang/Sema/Sema.h, `S.WeakUndeclaredIdentifiers[Name].insert(W)`
  (as ActOnPragmaWeakID)

Both compile with the unit's flags (u1.py SRC=). So the instance is first
made somewhere earlier in SemaDecl.cpp, likely while sizeof(pair<...>) could
not yet be evaluated (SetVector or WeakInfo incomplete), and the folded
base is never redone. Next: DUMPC/trace which use first instantiates
SmallVectorTemplateBase<pair<IdentifierInfo*, SetVector<WeakInfo...>>>.

## Reduced (31 Dec, claude/tempeh2 build)

Still fails at d91fd95c2f. blockred + linered on SemaDecl.cpp (20751 lines,
49 s per try) left two includes and one function:

    #include "clang/Sema/DelayedDiagnostic.h"
    #include "clang/Sema/Initialization.h"
    using namespace clang;
    void Sema::ActOnPragmaWeakAlias(IdentifierInfo* Name, IdentifierInfo* AliasName,
                                    SourceLocation NameLoc, SourceLocation AliasNameLoc) {
      Decl *PrevDecl = LookupSingleName(TUScope, AliasName, AliasNameLoc, LookupOrdinaryName);
      WeakInfo W = WeakInfo(Name, NameLoc);
      if (PrevDecl && (isa<FunctionDecl>(PrevDecl) || isa<VarDecl>(PrevDecl)))
        (void)WeakUndeclaredIdentifiers[AliasName].insert(W);
    }

(compile as clang/lib/Sema/SemaDecl.cpp with u1.py SRC=). Sema.h alone
with the same call compiles (above), so something in Initialization.h or
DelayedDiagnostic.h first makes SmallVectorBase<SmallVectorSizeType<pair<...>>>
while the pair is not yet complete; the folded Size_T is kept.

Reducing inside the headers is blocked: the --dump-pp output of the unit
(u1.py DUMPPP=1, crtl and predefs regions stripped) fails earlier, at
llvm::ErrorOr<DirectoryEntry &>(std::error_code), "no viable function for a
call to ErrorOr", so --dump-pp output is not a faithful stand-in for the
unit. That is a second, separate thing worth a look (the reducers want it).
Next: hdrred.py on Initialization.h's includes one by one (copies on an -I
path ahead of the real ones).

## Trigger found (31 Dec)

Of the two headers, clang/Sema/Overload.h alone (after Sema.h) is enough.
Its text inlined and reduced: 104 lines, kept as
~/.claude/projects/-home-neo-pxx/scripts/semadecl-mallocforgrow-red.cpp
(SRC= for u1.py, unit clang/lib/Sema/SemaDecl.cpp). Of OverloadCandidateSet
two members are both needed; dropping either one makes it compile:

    unsigned DeferredCandidatesCount : 8 * sizeof(unsigned) - 2;   // 30 instead: compiles
    using iterator = SmallVectorImpl<OverloadCandidate>::iterator;  // drop it: compiles

So evaluating a sizeof bit-field width, with the class's member alias
instantiating SmallVectorImpl<OverloadCandidate>, leaves the
SmallVectorBase<SmallVectorSizeType<pair<IdentifierInfo *, SetVector<...>>>>
of Sema.h's WeakUndeclaredIdentifiers with Size_T unfolded. A standalone
copy of that shape (own Vec/Impl/Base with the same conditional_t, a
holder of Vec<pair<int *, SetV<W>>>, a class with the sizeof width and
the alias) compiles and runs right, so the real headers add something
still unknown. Next: trace (DUMPC) where SmallVectorSizeType<pair<...>>
is first folded in the 104-line file, with and without the width line.

## The 104-line reduction is fragile: the outcome depends on the build (31 Dec)

- Full SemaDecl.cpp fails with every build tried: the RC (dd60c04858), the
  branch (d91fd95c2f), and an FPC -O2 build of the branch. So the bug is in
  the front end's logic, not a miscompile.
- The 104-line file fails only with the pxx-built compiler at d91fd95c2f.
  It compiles with the RC build, with pxx builds at 0600a071f5, 281418ec48
  and eeaf8c4465, with the FPC build of d91fd95c2f, and with FPC -gt, -gtt
  and -gttt builds (locals trashed). Adding any unrelated declaration
  anywhere (a member, a static before the namespace or after it) also makes
  it compile, and so does any respelling of the width expression with the
  same value.
- d91fd95c2f (a hash set in CxaSlotList) does not touch sema. A standalone
  Pascal program with its nested-function pattern gives the same output
  under FPC and pxx. So the commit is not itself wrong: it only shifts what
  memory holds.

So the real bug depends on something like memory contents or layout. Not
found: no address compares or address hashes in the cxx units; the
hash-consed types (CtTIntern) check the full key. Next candidates: a read
past the end of a dynamic array or a stale handle (an index into an array
that was regrown or reset), which FPC and pxx lay out differently. Suggested
tool: an FPC build with range checks (-Cr -Ci -Co) on the full SemaDecl.cpp.

## Range checks: five reads at index -1 fixed, the bug itself remains (31 Dec)

An FPC build with {$R+} in the cxx_*.inc units only
(~/.claude/projects/-home-neo-pxx/scripts/rcheck.sh TREE UNIT; whole-compiler
-Cr is refused on ARM constants) stopped five times on this unit, each a
read at index -1 of something not typed or not deduced yet: CxtArgsKey and
CxtArgsKeyS (an argument not deduced yet), CxsTryOperator (an untyped
operand), CxsConvert's array decay (an untyped source), CxbSizeAlign (an
array of unknown bound multiplied a size never set) and CxsNew (an untyped
new). All guarded. With them the unit runs clean under range checks and
still fails exactly as before, in every build: the bug is in the logic.
The 104-line reduction's dependence on layout was one of these reads.
Next: a reduction with the guarded build (it is deterministic now), from
the full unit again.

## Deterministic reduction with the guarded build (31 Dec, bb721244ab)

Sema.h + Overload.h still reproduces, now the same every run. The reduction
(547 lines, ~/.claude/projects/-home-neo-pxx/scripts/semadecl-mallocforgrow-red2.cpp,
SRC= for u1.py) needs all three of these; replacing any one compiles:

    // AmbiguousConversionSequence (inside ImplicitConversionSequence's union):
    using ConversionSet = SmallVector<std::pair<NamedDecl *, FunctionDecl *>, 4>;
    char Buffer[sizeof(ConversionSet)];                  // Buffer[64]: compiles
    // OverloadCandidateSet:
    unsigned DeferredCandidatesCount : 8 * sizeof(unsigned) - 2;   // 30: compiles
    using iterator = SmallVectorImpl<OverloadCandidate>::iterator; // dropped: compiles

Likely chain, not traced yet: the parser folds the bit-field width while
OverloadCandidateSet is open; something in that pulls the class's members
in, the alias instantiates SmallVectorImpl<OverloadCandidate>,
OverloadCandidate's layout reaches the union's Buffer bound, and
sizeof(SmallVector<pair<...>>) needs SmallVectorSizeType<pair<...>> while a
class around it is open (CxbLayout refuses an open class and sets
CxbSawCloning so the failure is not memoized). Some instance made then is
kept with conditional_t unfolded, and it is the one
SmallVector<pair<IdentifierInfo *, SetVector<...>>> later reuses. Candidate
culprit: an instance key that does not tell the two pair arguments apart,
or an unfolded alias instance (the sizeof argument keyed as its node 'n..'
by CxtArgsKeyS) memoized although CxbSawCloning was set. Next: DUMPC or
trace of the SmallVectorSizeType / conditional_t instances in the 547-line
file.

## Correction (31 Dec, 12:00): the reductions are not trustworthy

The test setup depends on generated clang/llvm tablegen headers ($S/optgen,
$S/llgen in the session scratchpad). The daily sweep removed them around
11:00; regenerated (ctgen.py: 139 ok, 2 failed; optgen.py; ompgen.sh), the
547-line reduction no longer fails the same way under either build (it
stops at "`FromTy` was not declared", a member the reducer had cut). An
FPC-built and a pxx-built trace compiler gave identical instance traces
(993 SmallVector/conditional instances) on it. So the "FPC passes, pxx
fails" difference and the 547-line chain above may be artifacts of the
generated headers changing under the reducer, not of the compiler.

What still holds: the full SemaDecl.cpp failed under every build tried,
with the original headers (FPC 11:00, RC, branch), and the five -1 reads
(bb721244ab) were real. To restart: put the generated headers somewhere
the sweep does not reach, check the full unit again, and reduce with a
test that also checks the unit still compiles up to the same error.

Restart, 31 Dec afternoon (headers in /data/tmp/pxx-cxxgen, out of the
sweep; test = the FIRST error of both the pxx-built and the FPC-built
compiler is SmallVector.h:444 mallocForGrow). The full unit fails that way
under both builds, so this is a front-end logic bug, not a self-host one.
Reduced (by hand after the reducer) to:

    #include "clang/Sema/Sema.h"
    #include "clang/Sema/Overload.h"
    using namespace clang;
    void g(Sema &S, IdentifierInfo *k) { (void)S.WeakUndeclaredIdentifiers[k]; }

Sema.h alone passes; Overload.h (or Initialization.h, which includes it)
after Sema.h fails. The failing call is the qualified base call in the
out-of-line SmallVectorTemplateBase<T,false>::mallocForGrow, T =
std::pair<IdentifierInfo*, SetVector<WeakInfo,...>>: the qualifier class
is SmallVectorBase<std::conditional_t<...>> with the conditional left
unfolded, so it is not a base of the object type. A copy of the same
MapVector type outside Sema (with or without Weak.h) passes. Repro files:
/data/tmp/pxx-sdred/t; reduction of the inlined Overload.h in
/data/tmp/pxx-sdred/r10.

Fixed. PXXDBG traces (cxe.fail plus probes in a scratch copy) showed the
chain: AlignedCharArrayUnion<DenseSetPair<WeakInfo>[2], LargeRep>, laid
out inside a SFINAE probe, has `buffer[std::max (...)]`; in a probe the
constexpr evaluator leaves std::max's body unanalysed, `__l.begin ()`
does not resolve, the bound does not fold, and CxbClass memoized the
failure. SmallDenseMap, SmallDenseSet, SetVector and the pair holding it
then failed for good, sizeof (pair) never folded, and
SmallVectorSizeType<pair> stayed an unfolded conditional_t. CxbClass0 now
treats a member whose array bound has not folded (CtTN < -1) as a
transient failure (CxbSawCloning), as it already did under cloning. The
full SemaDecl.cpp compiles with no error.
