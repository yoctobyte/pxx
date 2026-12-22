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
