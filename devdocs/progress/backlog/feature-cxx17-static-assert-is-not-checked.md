# feature: `static_assert` is parsed and never checked

The C++17 frontend parses `static_assert` (block scope, class scope and
namespace scope, collected in CpTopAsserts) but CxsStmt treats
cnkStaticAssert as a no-op. Nothing evaluates the condition:

    static_assert(sizeof(int) == 3, "boom");   // pxx: compiles, g++: error
    int main() { static_assert(1 == 2, "boom2"); }

Valid code is unaffected, but no `static_assert` in a cpp17 row or in the
LLVM unittests checks anything under pxx, and a wrong trait value (found
2026-12-16: an enum non-type argument made llvm's is_detected true in a
SFINAE return type) shows up only as a later overload error.

Making a false condition an error would surface every constexpr-evaluation
gap at once. First a census: evaluate every static_assert in the cpp17
rows, the cmake corpus and the LLVM units, report (do not fail) those
that come out false or unevaluable, and fix those before turning it into
an error. Owner when picked up: the template/constexpr lane.

## Progress 2026-12-22

Block-scope static_asserts (in function bodies, template instances
included) are now analysed as a probe and evaluated
(CxsCheckStaticAssert): a false one prints `pascal26: warning: FILE:LINE:
C++: static assertion failed: MSG`, an unevaluable one says nothing.
Still open: namespace-scope (CpTopAsserts) and class-scope asserts, then a
census of the warnings over the rows and corpora (for the regression
round), then making a false one an error.

## Progress 2026-12-22 (2)

Namespace-scope static_asserts are checked too (CxsCheckTopAsserts at the
end of CxsAnalyze, each in the scope it was written in, none inside a
template). Toy /data/tmp/nj-red/ac/ns.cpp with string/vector/map/variant/
functional/memory/tuple/optional/array included: exactly the 2 asserts g++
rejects warn, no others. Left: class-scope members, a census, then an error.

## Progress 2026-12-22 (3)

Class-scope static_asserts: a plain class's (nested ones too) were already
checked through CpTopAsserts. A class template's are now checked once per
instance made from its primary pattern (CxsCheckInstAsserts: the condition
cloned under the instance's arguments). Toys cls.cpp, clt.cpp, ns.cpp in
/data/tmp/nj-red/ac warn exactly where g++ errors. Left: a member
of a partial specialization, member templates, the census, then an error.

## Census (claude-cxx, 2026-12-26)

All test/cpp17 tests compiled, static_assert warnings collected
(scratchpad sac/census.py). Before 947332a79d: 48 warnings, 4 distinct
asserts, all false alarms (chrono.h:519 x34, chrono.h:928 x12, two more).
After: 2 left, both still false alarms (g++ accepts):
- /usr/include/c++/15/ext/numeric_traits.h:66 "invalid specialization"
  (locale_facets.cpp)
- test/cpp17/wide_literals.cpp:17 (the test's own assert)
Fix those, census cmake/llvm, then make a false one an error.

## After a0b4136fa9 / ad32faf3a8 (claude-cxx, 2026-12-26)

test/cpp17: one warning left, numeric_traits.h:66 for __int128 (the
predefs mode, bug-cxx17-predefs-are-neither-strict-nor-gnu-mode);
wide_literals' own assert now holds (wide literal units).
llvm units (ConstantFolding, APInt, Instructions, raw_ostream): one each
in ConstantFolding and Instructions, stl_vector.h:470 "std::vector must
have a non-const, non-volatile value_type", for a vector<const unsigned
char> instance (debug print in CxsCheckInstAsserts). g++ never makes that
class; pxx makes it somewhere, likely deducing ArrayRef<const uint8_t>'s
`template <class A> ArrayRef (const std::vector<T, A> &)` against a real
argument (a small ArrayRef model does not warn). Before a false assert
can be an error, pxx must not instantiate a class only named in a
candidate's parameter type, or the check must skip such instances.

More llvm units (Local, SimplifyCFG, SROA, InstCombineCalls, DAGCombiner,
ScalarEvolution: all compile): each has the vector<const T> warning; 
DAGCombiner also twice PointerIntPair.h:172 "PointerIntPair with integer
size too large for pointer", for PointerIntPairInfo<const llvm::Loop *, 1
and 2, PointerLikeTypeTraits<...>>: pxx counted 0 low bits free for
const Loop *. A model with llvm's PointerIntPair.h gives g++'s 3 bits for
a complete class and does not instantiate the Info for a member over a
forward-declared one, so Loop is likely incomplete where pxx makes that
Info in DAGCombiner (alignof an incomplete class taken as 1): the same
eager-instantiation question as vector<const T>. If Loop were complete
there it would be a real mask bug; not confirmed either way.

Who makes vector<const unsigned char> (llvm Local.cpp; a CpError trap
in CxtInstantiateClass0 for a const vector element, outside probes, and
gdb): the first one comes at PassManager.h:655 (an explicit
specialization of FunctionAnalysisManagerModuleProxy::Result::invalidate)
through CxtFoldArg -> CxeEval -> CxrValueTrait -> CxrConvertible
(cxx_traits.inc:491) -> CxsResolveT -> CxsPrepClass (several levels) ->
CxtInstantiateClass -> CxtCloneMembers (cxx_template.inc:4680) ->
CxtSubstType of a member's type -> CxtInstantiateClass (1819) of
vector<const unsigned char>. That is, cloning the members of an instance
over `const unsigned char` (most likely ArrayRef<const uint8_t>, whose
`std::vector<T> vec () const` names it) instantiates every class a
member's type names, where g++ only names it until the member is used.
A fix makes CxtSubstType of a member's declared type not instantiate a
template-id (or a check skips instances made only that way); either is a
large change for a warning, so it waits for the error step.

Lazy member return types (claude-cxx, 2026-12-26, not landed; local
branch claude/lazyret2 in /data/tmp/pxx-cxx-wt3, f0661933aa + WIP
e0e71a3df4). vector<const T> is made twice over: CxtCloneMembers
substitutes each member function's type (cxx_template.inc, CxtSubstType of
the return), and CxsPrepClass resolves each member function's signature
(cxx_sema.inc, the cdkFunc arm), both instantiating every class
template-id a return type names. The branch leaves a return type a
template-id when its class has no instance yet (flag CxtRetLazy in the
clone, CxsRetLazy in sema when the class prepared is an instance), as
CxsSigPrepCls already does for signatures naming the class itself.
Result: the models (test a_member_functions_return_type_is_made_where_the_
function_is_used, plus Ref<const char> with a declared-only vec) lose
both stl_vector.h warnings with g++ output; llvm Local.cpp compiles with
no warning. But ConstantFolding.cpp:341 then fails, `no viable function
for a call to getType` on GEP->getType() where GEP is
`auto *GEP = dyn_cast<GEPOperator>(CE)` (decltype(auto) through
CastInfo::doCastIfPossible), and DAGCombiner fails at Recycler.h:35
(template argument 2 of Recycler not a constant). Making CxsFuncRet
resolve the return type did not help: some other reader of a member
function's return type (deduction of decltype(auto)/auto from a call,
or the return-type read in cxx_template) still sees the template-id.
Next: reduce the dyn_cast<GEPOperator> case and find that reader.

Fixed 12-26 (claude-cxx, the commit adding test/cpp17/a_class_template_over_const_t_naming_vector_t_in_signatures_asserts_nothing.cpp): the vector<const unsigned char> pair came from instances only a declaration's signature named (ArrayRef<const uint8_t>'s std::vector<T> constructor and conversion). CxtInstantiateClass now records an instance asked for outside any signature (and outside what such a signature instance needs itself), and CxsCheckInstAsserts checks only those. An instance a by-value return makes complete without any request is not counted, so a real failure can go unreported there; it is a warning only.

12-27: with 9bb92dec00 + 11179d835b the PointerIntPair.h:172 warnings are gone as well: ValueTracking.cpp, AsmWriter.cpp, Evaluator.cpp, ConstantFolding.cpp, CodeGen/Analysis.cpp and Loads.cpp compile with no static_assert warning. The remaining work on this ticket is the census and making a false condition an error.
