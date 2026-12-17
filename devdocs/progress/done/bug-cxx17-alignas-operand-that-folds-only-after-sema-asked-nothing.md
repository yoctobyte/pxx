---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: in a class template instance, an alignas operand that does not fold at clone time (std::max over a braced list, directly or through a static constexpr member) was dropped, so the member and class had alignment 1
---

# An alignas operand that folds only after sema asked nothing

llvm's AlignedCharArrayUnion:

    static constexpr std::size_t Align = std::max({alignof(T), alignof(Ts)...});
    alignas(Align) char buffer[std::max({sizeof(T), sizeof(Ts)...})];

CxtFoldAlignReq folds the operand when the member is cloned. The
evaluator cannot fold a braced list that sema has not turned into an
initializer_list. In that case the fold failed and the instance's field
kept no alignas request (CtDAlignReq -1), so the union had alignment 1.
unittests/Support AlignOfTest.BasicAlignedArray failed 14 checks.
`std::max(a, b)`, and the same expression as an array bound, folded,
because CxsResolveT analyses a substituted bound before evaluating it.

Fix:
- compiler/cxx_template.inc CxtFoldAlignReq: an operand that does not
  fold is substituted (CxiNode / CxiNodeFresh, as CxtArrayBound does)
  and kept on the instance's member.
- compiler/cxx_abi_bridge.inc CxbAlignReq: such an operand goes to a new
  hook, CxtAlignEval.
- compiler/cxx_sema.inc CxsAlignEvalIn, installed as that hook: it
  analyses the operand in the member's scope, instantiates the static
  members it names and analyses their initializers (CxsAlignVarInits),
  then evaluates.

Not covered: `alignas (Ts...)`, a pack expansion inside alignas. It is
still ignored. llvm's header avoids that form.

Test: test/cpp17/alignas_of_a_static_member_folded_from_an_initializer_list.
The published compiler fails on it.
