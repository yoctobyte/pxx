---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a static member whose initializer folds over the class pack read as false in a member type
---

`static constexpr bool B = !(std::is_reference_v<decltype(*std::declval<Its>())> && ...);` then `using H = std::conditional_t<B, std::optional<V>, V *>;`: as the instance's member types are substituted, B names the pattern's member. Its initializer folds over the class's pack, which the pattern cannot expand, so the evaluation failed and H was the wrong arm (sizeof 4, not a pointer). CxeName now takes the bound instance's member (CxtBoundInstance), whose cloned initializer expands the pack. llvm concat_iterator's handle_type, STLExtras.h:1109 "indirection through a non-pointer".

Test: cpp17/static_member_folding_over_the_class_pack_picks_a_member_type.
