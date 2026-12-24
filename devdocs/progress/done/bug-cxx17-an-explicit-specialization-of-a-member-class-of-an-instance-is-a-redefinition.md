# bug: an explicit specialization of a member class of a class template's instance is a "redefinition"

Blocks about 60 llvm units (LoopAnalysisManager.h:90 and
CGSCCPassManager.h:174, "redefinition of `Result` (at `{`)"): 
`template <> class LoopAnalysisManagerFunctionProxy::Result { ... };` where
the proxy is an alias of InnerAnalysisManagerProxy<LoopAnalysisManager,
Function>, whose primary template DEFINES its member class Result.

Repro (g++ prints `2 1`):

    #include <cstdio>
    template <class AM, class IR> struct Proxy {
      class Result { public: explicit Result(AM &a) : a(&a) {} int which() { return 1; } AM *a; };
      Result run(AM &a) { return Result(a); }
    };
    struct LAM {}; struct Fn {}; struct Other {};
    using LProxy = Proxy<LAM, Fn>;
    template <> class LProxy::Result {
    public: explicit Result(LAM &a) : a(&a) {} int which() { return 2; } LAM *a;
    };
    int main() { LAM l; Other o; LProxy p; Proxy<Other, Fn> q; std::printf("%d %d\n", p.run(l).which(), q.run(o).which()); }

What I found (CpParseClassSpec, cxx_parse_decl.inc): the qualified name
gives sc = 222, d = the `Result` found there, CtDFlags without
cdfInstantiated, CtDPattern = -1, cdfDefined set; CpScope is the empty
`template <>` scope (cskTemplate, no parameters). So `LProxy::` resolved
to a scope whose Result is already defined: either the primary's own
pattern scope, or an instance whose members are not flagged as clones.

Tried (reverted): when defining, with sc >= 0, under `template <>`, and d
an instantiated clone (then: the owner of sc an instance), give d a fresh
inner scope and clear cdfDefined, CtDPattern and CtDBases. Neither
condition held. Next: print CtSOwner[sc] and its flags/CtDTArgs to see
which scope `LProxy::` gives, then make the specialization the
instance's member (an instance made through CpSpecScopeHook if needed),
so that Proxy<LAM, Fn>::run's Result is the specialization.

## Fixed (claude-cxx, 2026-12-25)

Two causes. Written out (`Proxy<LAM, Fn>::Result`), the qualifier named
the instance, whose Result was its clone of the primary's: now replaced
(fresh scope, not defined, no pattern) when an empty `template <>` defines
it. Through the alias (`LProxy::Result`), the qualifier was the primary's
own scope (CpInnerOf of a typedef of a template-id): in a declarator or
under an empty `template <>`, CpParseQualifier now takes the instance's
scope (CpSpecScopeHook). Test
an_explicit_specialization_of_an_instances_member_class_replaces_it.
