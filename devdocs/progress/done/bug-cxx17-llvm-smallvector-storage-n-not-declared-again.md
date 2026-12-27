# bug: "`N` was not declared" at SmallVector.h:1112 again (Evaluator.cpp, GlobalOpt.cpp)

llvm lib/Transforms/Utils/Evaluator.cpp and lib/Transforms/IPO/GlobalOpt.cpp
(both include llvm/Transforms/Utils/Evaluator.h) fail with
`SmallVector.h:1112: C++: \`N\` was not declared (at \`N\`)`, in
SmallVectorStorage's `alignas(T) char InlineElts[N * sizeof(T)];`.

CxeArgClosed (cxx_constexpr.inc) fixed one path to this message for
unittests/Support/Path.cpp; this is another one. Evaluator.h has
`struct MutableAggregate { Type *Ty; SmallVector<MutableValue> Elements; }`
with MutableValue holding a PointerUnion<Constant *, MutableAggregate *>
(the default inline count through CalculateSmallVectorDefaultInlinedElements,
sizeof (SmallVector<T, 0>)). A small model of that shape (incomplete Agg,
default N from sizeof (SV<T, 0>)) compiles and runs right, so the trigger
is something more. Needs a reduction of Evaluator.cpp (g++ -E, then cut).

Found by claude-cxx, 2026-12-24 night, in the llvm Analysis closure run.

## Reduced (claude-cxx, 2026-12-25)

With the llvm flags of Evaluator.cpp, this file alone fails the same way:

    #include "llvm/Transforms/Utils/Evaluator.h"
    int g(llvm::Evaluator *e) { return e ? 1 : 0; }

while `int g() { return 0; }` after the same include compiles. So naming
the class Evaluator (a pointer parameter is enough) triggers it,
presumably sema preparing Evaluator and its nested MutableValue /
MutableAggregate (SmallVector<MutableValue> Elements, default inline
count) and its members (SmallVector<Function *, 4> CallStack,
SmallVector<std::unique_ptr<GlobalVariable>, 32> AllocaTmps, DenseMap
MutatedMemory, SmallPtrSet...). A model with those shapes (nested
private Agg/Val, SV<Val> with the default from sizeof (SV<T, 0>), SV<T *,
4>, the outer class named through a pointer) compiles. Next: cut
Evaluator.h's member list down on a copy (in the scratchpad, -I before
llvm's include dir) until it passes.

## Reduced further (claude-cxx, 2026-12-25)

This header, in place of llvm/Transforms/Utils/Evaluator.h (a copy under
an -I before llvm's), with `int g(llvm::Evaluator *e) { return e ? 1 : 0; }`,
still fails:

    #include "llvm/ADT/DenseMap.h"
    #include "llvm/ADT/PointerUnion.h"
    #include "llvm/ADT/SmallVector.h"
    namespace llvm {
    class Constant; class GlobalVariable; class Type;
    class Evaluator {
      struct MutableAggregate;
      class MutableValue {
        PointerUnion<Constant *, MutableAggregate *> Val;
      public:
        MutableValue(Constant *C) { Val = C; }
        MutableValue(const MutableValue &) = delete;
        MutableValue(MutableValue &&Other) { Val = Other.Val; Other.Val = nullptr; }
        ~MutableValue() {}
      };
      struct MutableAggregate {
        Type *Ty;
        SmallVector<MutableValue> Elements;
      };
      DenseMap<GlobalVariable *, MutableValue> MutatedMemory;
    };
    }

It passes with a plain `MutableAggregate *` for the PointerUnion, with an
unrelated PointerUnion<Constant *, int *>, or without the MutatedMemory
member (a SmallVector<MutableValue, 2> in its place still fails; deleting
the copy constructor does not matter). So: PointerUnion<..., MutableAggregate *>
named while MutableAggregate is incomplete, whose traits take its alignof
(PointerLikeTypeTraits<T *>::NumLowBitsAvailable), and MutableAggregate
holding SmallVector<MutableValue> with the default inline count (sizeof
of SmallVector<MutableValue, 0>, MutableValue still being defined). A
hand model of lazy alignof traits (PIP with a static_assert in a member)
passes; llvm's PointerIntPair / PointerUnionUIntTraits shape is next.

Also passing in place of the PointerUnion member: PointerIntPair<void *, 1,
int, pointer_union_detail::PointerUnionUIntTraits<Constant *,
MutableAggregate *>>; a static constexpr NumLowBitsAvailable of
PointerLikeTypeTraits<MutableAggregate *>; PointerIntPair<MutableAggregate *,
1>. So it is PointerUnion's own class (PointerUnionMembers, CRTP over
PointerUnion<PTs...>), not the traits. Repro files:
/tmp/claude-1000/s/156743642198/scratchpad/svred (run2.sh, min1.h; scratch).

Lead (not verified): SmallVector.h:1112 is SmallVectorStorage's `char
InlineElts[N * sizeof (T)]`. With T = MutableValue still incomplete the
bound is left unfolded (CxbSizeAlign's ctkArray branch folds such bounds
later), and that later fold, outside the instantiation, finds the name N
unbound. The memo fix for BasicAATest (c0aee3b34f's successor) does not
change it.

Traced (temporary PXXDBG lines, not committed): the error is not the
late fold. It comes from CxsName with CxtCtxN = 3, CxtCtxBase = 2,
CxtCloningN = 2, set by CxeEval's cnkNoexcept branch
(cxx_constexpr.inc, "the copy's names are not the outer template's
parameters any more": CxiOperandIsolated, then CxtCtxBase := CxtCtxN).
Under that noexcept's analysis SmallVectorStorage<MutableValue, N> is
cloned and its bound is analysed by name in CxsScope 16282, which does
not see the template's N. Next: print which noexcept operand (likely a
move constructor's noexcept over MutableValue or PointerUnion) and the
scope the bound is analysed in; the clone should analyse its members in
its own scope.

More: the noexcept copy is at /usr/include/c++/15/type_traits:3250; the
classes being cloned at the error are PointerUnion and a tuple; CxsScope is
a class scope (kind 2) owned by SmallVectorStorage (SmallVector.h:1111).

Tried 2026-12-25 night: letting CxtBound bind the exact parameter decl
below an isolation base (CxtCtxBase) changes nothing. The failure is
the name lookup, before any binding: "`N` was not declared" means CxsName
found no declaration named N from CxsScope, the clone's class scope,
whose parent chain has no template-parameter scope. So the bound node
analysed there is the pattern's, not substituted: the array bound of the
cloned member InlineElts must be substituted when the clone is made (or
analysed in the pattern's scope with the instance's arguments bound),
not looked up by name later from the instance.

Where to look next: CxtArrayBound (cxx_template.inc) substitutes an
unfoldable bound (N * sizeof (T), T incomplete) into a fresh node only
when CxtCtxN > CxtCtxBase, through CxiNodeFresh / CxiNode, whose name
substitution asks CxtBound. If the binding for N is not found there
(below the noexcept's base, or matched by depth/index against another
declaration), the name stays N and the later analysis from the clone's
scope reports it undeclared. An exact-decl fallback in CxtBound alone did
not help, so print, at CxtArrayBound for SmallVectorStorage, CxtCtxN,
CxtCtxBase and whether the fresh node still holds the name.

## A standalone repro (claude-cxx, 2026-12-25 night)

Nine lines, no llvm (g++: "64 68"; pxx: "n1.cpp:3: `N` was not declared"):

    #include <cstdio>
    #include <utility>
    template <class T, unsigned N> struct SV { alignas(T) char Inl[N * sizeof(T)]; };
    template <class M> struct PVS { SV<M, 8> Set; };
    using PS = PVS<std::pair<int, int>>;
    template <class S, class B> struct W : B, S {};
    struct A { int a; };
    struct X : W<PS, A> { using Base = W<PS, A>; };
    int main() { std::printf("%d %d\n", (int)sizeof(PS), (int)sizeof(X)); }

Needed: the member alias naming the base (`using Base = W<PS, A>;`), the
wrapper template W, and std::pair as the element (a plain two-field
template Pr<int, int> passes, so it is pair's noexcept special members, as
the trace above found). The same root fails Attributor.h's
`sizeof (PotentialLLVMValuesState)` (bug-cxx17-llvm-attributor-pair-member-type-stays-a-template-id):
with llvm's SmallVector the bound folds differently and the error is "cannot
lay out SmallVectorTemplateCommon" instead.

## First layer fixed (claude-cxx, 2026-12-25 night)

Traced: CxtArrayBound copies the bound with CxiNodeFresh under the right
context (SV's T and N on top), but CxiTParam looks the name up from
CxiCurScope: the bound's nodes have no scope (CtNScope -1) and
CxiCurScope is whatever scope asked for the instantiation (here inside
std::pair's noexcept), so N was not found and the copy kept the name.
Fix: while CxtArrayBound copies a bound, a name the scope lookup finds
nothing for is the top context's template parameter of that name
(CxiBoundParams). The nine-line repro passes (test
cpp17/an_array_bound_cloned_under_a_noexcept_names_its_own_template_parameters).

Not fixed yet, the next layer: Evaluator.cpp now stops at SmallVector.h:444
("no viable function for a call to mallocForGrow"), Attributor.cpp at
4167 (cannot lay out SmallVectorTemplateCommon), GlobalOpt.cpp crashes
(rc -11) after a false static assertion (stl_vector.h:470, "std::vector
must have a non-const, non-volatile value_type"). The llvm-free model for
the next layer adds a base sized by its argument:

    template <class Size_T> struct VB { void *B; Size_T Size = 0, Cap = 0; };
    template <class T> using SzT = std::conditional_t<sizeof(T) < 4, unsigned long, unsigned>;
    template <class T> struct VC : VB<SzT<T>> { T *data() { return (T *)this->B; } };
    template <class T, unsigned N> struct SV : VC<T> { alignas(T) char Inl[N * sizeof(T)]; };

with the repro's PVS / W / X over std::pair<VAC, VS> (scratchpad
att2/m1.cpp): "cannot lay out class VC, which has bases". VC's base is
built while sizeof (pair) does not fold, and is not built again.

## The next layer, diagnosed (claude-cxx, 2026-12-25 late)

With the model att2/m1.cpp (VC<T> : VB<SzT<T>>, SzT = conditional_t<sizeof
(T) < 4, ...>, over std::pair<VAC, VS>), debug prints in CxsPrepClass
show: VC's base resolves to a class VB<...> whose argument is still the
alias specialization conditional_t<...> (ctkSpecial, CxtAliasOf >= 0).
VB was instantiated keyed by an alias that did not fold, because sizeof
(std::pair<VAC, VS>) was asked while that pair was itself being
instantiated (VC is prepared from inside pair's noexcept evaluation).
CxsPrepClass runs once per class (CxsPrepped), so VC's base is never
built again, and its layout fails ("cannot lay out class VC, which has
bases"). In llvm: SmallVectorTemplateCommon's base
SmallVectorBase<SmallVectorSizeType<T>>, hence Attributor's lay-out
error, Evaluator's "no viable mallocForGrow" (this->mallocForGrow
through the wrong base instance) and probably GlobalOpt's crash.

Two directions, neither tried:
1. In CxsResolveT's ctkSpecial branch, do not instantiate a class
   template while one of its type arguments is an alias specialization
   that does not fold (leave the template-id, unmemoized), and let
   CxsPrepClass / the layout resolve a still-special base again later
   (CxsPrepped stops a second prep today).
2. Let sizeof of a class still being instantiated succeed once all its
   fields are cloned (pair's first and second come before its
   constructors and their noexcept), so the alias folds in time.
Either is a core change: needs the row, the llvm canaries
(ConstantFolding, CodeGen/Analysis, Loads, SROA) and the harnesses.

## Direction 1 tried (claude-cxx, 2026-12-26)

In CxtInstantiateClass0, after the arguments are completed: refuse
(Result -1) while a type argument is an alias specialization that
CxtDeAlias cannot fold. For att2/m1.cpp, VB's argument is
`std::conditional_t<...>` with CxtIsAliasSpec TRUE but also CxtDependent
TRUE (the sizeof (std::pair<...>) operand counts as dependent there), so
a "not dependent" condition never fired; without it, VC's base stays a
template-id and layout says "a base is not a class". Resolving a still-
special base at layout (CxtResolveHook in cxx_abi_bridge.inc's base loop)
did not help: the type still does not resolve then, so the dependence
looks sticky in the type itself (the sizeof node marked dependent once),
not only early. Next: find why CxtDependent is TRUE for
conditional_t<sizeof (pair<VAC, VS>) < 4, ...> when every name in it is
concrete; that is probably the real root.

Why it is dependent: CxtSubstArgs keeps the PATTERN's node for a value
argument that does not fold (only a local of the body being cloned is
substituted, CxiNode), so `sizeof (T) < 4` still names T. Substituting
every unfolded dependent value node there (CxiNodeFresh / CxiNode when
CxtCtxN > CxtCtxBase) turns m1.cpp into "template instantiation depth
exceeds the maximum of 600 ... at StateWrapper": too broad as is. A
narrower form (only a sizeof/alignof operand naming a class still being
instantiated, or substituting the node only when the instance is keyed)
is the next try.

## Close, not landed (claude-cxx, 2026-12-26 morning)

Branch claude/valargsz, 4185bfff61 (in /data/tmp/pxx-cxx-wt3; cherry-pick
it): CxtSubstArgs substitutes (CxiNodeFresh / CxiNode) an unfolded value
argument whose node asks sizeof or alignof (CxtNodeHasSizeof). att2/m1.cpp
prints g++'s "208 216" (the commit adds it as test
a_sizeof_argument_that_does_not_fold_yet_is_substituted_under_the_arguments),
llvm Attributor.cpp and AttributorAttributes.cpp compile, ConstantFolding,
CodeGen/Analysis, Loads still compile; Evaluator still stops at
SmallVector.h:444 mallocForGrow; GlobalOpt now reports instantiation depth
at line 2766 (it segfaulted before).

But cx17row: 3 not SAME, among them
a_partial_specializations_sfinae_sizeof_reached_from_a_function_body_fails_the_match
(type_traits:1673 instantiation depth) and
a_using_declaration_bound_before_its_base_folded_names_the_member_of_the_real_base
(cannot lay out TB). Narrower conditions tried, each keeps the row tests
but loses m1.cpp: only a sizeof whose operand (substituted) is a class in
CxtCloningCls; only outside a SFINAE probe (CxtProbe = 0; this also lost
the two tests, so m1's case is inside a probe). Next: find what in those
two tests the substitution changes (the SFINAE one probably wants the
pattern node kept so the probe fails instead of recursing).

Narrowing tried after that (all on top of 4185bfff61, none kept):
- sizeof operand, substituted, a concrete template-id (ctkSpecial, not
  dependent) or an instance of a busy template (CxtTmplBusy): m1 and the
  SFINAE test pass, the using-declaration test (cannot lay out TB) fails.
- additionally keep the substituted node only when CxtFoldArg folds it to
  a literal: both row tests pass, m1 fails again (pair<VAC, VS> does not
  fold there either).
- in both m1 and the using-declaration test the operand's template is the
  class being cloned at that moment (c0 = pair / unique_ptr, CxtTmplBusy
  TRUE), so that does not tell them apart. The using-declaration test
  reaches the place 589 times, m1 once. The difference is downstream: with
  the substituted node m1's VB<...> lays out later and the test's
  VB<conditional_t<sizeof (unique_ptr<RG>) < 4 ...>> does not (RG's size
  waits on a constexpr initializer_list call). Next try: make layout fold
  such a base's argument again (CxbClassOf of a VB keyed by an unfolded
  but now-foldable value), instead of choosing in CxtSubstArgs.

Why the using-declaration test and m1 differ: in the test the dependent
base is substituted again during member lookup, under the right context;
in m1 only at layout, under whatever context is in force. Tried (on
master, without 4185bfff61): in CxbClass0's base loop, a base whose type
is CxtDependent is substituted under the class's own arguments
(CxtPushEnclosing (CtDInner[d]) ... CxtPopCtx). Both row tests keep
passing, m1 still "cannot lay out VC ... a base cannot be laid out": so
VC's base is already a VB instance that is not CxtDependent at that level
(its Size_T argument, the unfolded conditional_t, is what fails in VB's
own layout). Next: the same own-context substitution in VB's layout for
a member whose type is such an argument, or key the VB instance by the
DeAliased argument once it folds.

2026-12-26 (claude-cxx): two more llvm units in this family, both behind
Evaluator.h (SmallVector<MutableValue>, MutableValue holding a
PointerUnion over Evaluator::MutableAggregate before it is complete):
- lib/Transforms/Utils/Evaluator.cpp: SmallVector.h:444, `no viable
  function for a call to mallocForGrow` (master too);
- WholeProgramDevirt.cpp and IPO/GlobalOpt.cpp: SmallVector.h:1195, `the
  value of argument 2 of template SmallVector is not a constant pxx can
  evaluate: an unbound template parameter N`. Both used to segfault in the
  static_assert check first (ticket
  bug-cxx17-llvm-wholeprogramdevirt-compiler-recurses-without-end), which
  hid this error; with that fixed it is what is left.

Where the unbound N of the Evaluator.h units comes from (claude-cxx,
12-26, trap in CxtNoteUnfolded for SmallVector argument 2, debug build on
top of 882232c407, repro `Evaluator Eval(DL, nullptr);`):
CxtCloneMembers -> CxtSubstType of a member's signature -> CxtSubstArgs
-> CxtFoldArg -> CxeCall of a constexpr function -> CxsAnalyseConstexpr ->
CxsFunction (its body) -> CxsPrepClass chain -> CxsPrepClass's member
function signature arm (cxx_sema.inc:619) -> CxsResolveT ->
CxtInstantiateClass of SmallVector<X, N>, N unfolded. Not fixed by
claude/valargsz (4185bfff61), not by also skipping names that find a
cdkTValueParm in CxsCheckUnfolded's bare-name skip. A model of the
default N over a PointerUnion of an incomplete class (sizeof of it) does
not reproduce it: g++ and pxx agree.

Evaluator.cpp's mallocForGrow error (master and e758e73fe0), a 30-line repro on llvm's own headers (PointerUnion.h, SmallVector.h, Casting.h; the flags of any llvm unit):

    #include "llvm/ADT/PointerUnion.h"
    #include "llvm/ADT/SmallVector.h"
    #include "llvm/Support/Casting.h"
    using namespace llvm;
    struct Ty { int k; };
    struct C { Ty *T; Ty *getType() const { return T; } };
    class Ev {
      struct Agg;
      class Val {
        PointerUnion<C *, Agg *> V;
      public:
        Val(C *c) { V = c; }
        Val(const Val &) = delete;
        Val(Val &&O) { V = O.V; O.V = nullptr; }
        bool makeMutable();
      };
      struct Agg {
        Ty *T;
        SmallVector<Val> Elements;
        Agg(Ty *t) : T(t) {}
      };
    public:
      bool run(C *c);
    };
    bool Ev::Val::makeMutable() {
      Agg *A = new Agg(nullptr);
      A->Elements.reserve(4);
      A->Elements.push_back(Val(nullptr));
      V = A;
      return true;
    }
    bool Ev::run(C *c) { Val v(c); return v.makeMutable(); }

pxx: SmallVector.h:444 no viable function for a call to mallocForGrow; the candidate is SmallVectorBase<unsigned int>::mallocForGrow, the object SmallVectorTemplateBase<Val, false>. Needs the PointerUnion over Agg (a PointerUnion<C *, Ty *> compiles) and a Val that is not trivially copyable (the trivially copyable base has no mallocForGrow call). A self-contained model with ConstantLog2, a PointerUnion stand-in and a base chosen by sizeof (T) < 4 does not reproduce it. Guess, unproven: the instance's base SmallVectorBase<SmallVectorSizeType<Val>> was chosen while sizeof (Val) was not known (uint64_t), the qualified name later picks uint32_t.

The guess is wrong (static_asserts added to the repro): SmallVector<Val> does derive from SmallVectorBase<uint32_t> and sizeof (Val) is 8. So the base is right and an argument does not match: the note lists the fourth as `long unsigned int`, the parameter NewCapacity is `size_t &`; perhaps the lvalue reference parameter reads as a prvalue in this instance. Next: a debug build, break in the overload check for mallocForGrow, and see which argument fails.

mallocForGrow, found (prints in CxoRow on the repro): the object conversion fails, not an argument. The object is SmallVectorTemplateBase<Val, false> -> SmallVectorTemplateCommon<Val> -> SmallVectorBase<X> with X not a builtin: SmallVectorSizeType<Val> (a conditional_t on sizeof (Val) < 4) left unresolved, as this instance chain was made while Val was not complete yet (sizeof failed). The candidate is the real SmallVectorBase<unsigned int>, so *this does not convert. g++ makes SmallVector<Val> only where Agg is defined, Val complete. Fix directions: do not instantiate a class whose base arguments do not resolve (leave the template-id, as the lazy return-type branch claude/lazyret2 does for return types), or redo the base chain of such an instance when it is prepared later. Same family as the vector<const T> and PointerIntPair warnings (eager instantiation over an incomplete class).

Also tried: an alignof of a class not laid out yet fails while a layout CxeSizeAlign started is running (so alignof (Agg) would not lay Agg out inside Val): no change to either repro, so the early SmallVector<Val> does not come from a layout begun there. Both errors look like one design problem: instances made while an argument class is incomplete keep what failed (an unresolved SmallVectorSizeType, an unbound N). This wants an owner-level decision on deferring such instances, not another narrow guard.

Tried (claude-cxx 12-26 late; patch in the claude-cxx helper scripts, wip/redo-bases.patch): when a member call's object conversion fails, redo the bases of each class in the object's first-base chain whose base has an unresolved or still dependent type argument, then convert again. The chain is SmallVectorTemplateBase<Val,false> -> SmallVectorTemplateCommon<Val> -> SmallVectorBase<X>, X still dependent (SmallVectorSizeType<T> as written, never substituted). With the redo the repro still fails: either CxtRedoBases refuses SmallVectorTemplateCommon<Val> (its checks: primary template at namespace scope, no pack base) or substituting the base again returns the same class. Next: print CxtRedoBases' result and the new base there.

Fixed by 9bb92dec00 (claude-cxx 12-27): the cause was CxsResolveT preparing the class a pointer points to. PointerUnion<C *, Agg *> cloned inside the layout of Val reached tuple<C *, Agg *> through a constexpr call in a member signature; the call's body analysis resolved a constructor signature naming Agg *, which prepared Agg and made its SmallVector<Val> field while sizeof (Val) was not known. A pointer or reference to a class that is no template instance now prepares nothing. Evaluator.cpp, WholeProgramDevirt.cpp and GlobalOpt.cpp compile; cpp17 row green (742). A self-contained test is still to come (cvise of the llvm-header repro was at 7.6 KB); then this ticket moves to done.

Test: test/cpp17/a_pointer_to_a_class_defined_later_makes_no_vector_of_an_incomplete_class.cpp (hand-finished from a cvise run of the llvm-header repro; master before 9bb92dec00 fails it: invalid operands to >= on the unresolved size type). Done.
