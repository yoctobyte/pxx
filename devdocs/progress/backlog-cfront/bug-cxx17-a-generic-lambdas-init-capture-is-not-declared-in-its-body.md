# bug: a generic lambda's init-capture is "not declared" in its body

    int k = 4; auto f = [x = k](auto a) { return a + x; }; f(3);

pxx: "`x` was not declared (at `x`)". g++: 7. A non-generic lambda with an
init-capture works. Blocks llvm lib/Transforms/Vectorize/VPlanTransforms.cpp:3241
(`[WideMember0, Idx = I](const auto &P) { ... Idx ... }`).

Cause: CxsLambda (cxx_lambda.inc) puts init-capture variables in a block
scope `ics` inserted between the pattern operator()'s parameter scope and
its parent (the template scope, 221 below). CxtInstantiateFunc0
(cxx_template.inc, `CxiNewPS := CtScope(CtSKind[oldPS], CtDScope[spec],
spec)`) parents the instance's parameter scope on CtDScope[spec] (the
closure, 222), so the instance's body never sees ics. Debug: oldPS 224,
parent 226 (cskBlock), its parent 221, CtDScope[spec] 222.

Tried (reverted): a fresh block scope under CtDScope[spec] holding
cdkUsing decls targeting each init-capture var, as the instance's parent.
Sema then finds x, but the C names the pattern's local (`undeclared
identifier 'l654_x'`): the use is not mapped to the closure's field, so
CxsLambdaCapture/CxlFind must also run (or the instance's body analysis
must know it is inside the closure for those decls). Next: see how a
by-copy explicit capture `[k](auto a)` gets mapped in an instance
(CxlPrescanNode at pattern time) and do the same for init-captures.
