---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a class whose size was asked for while it was being prepared (a constructor's `T const *` prepared T, whose std::set<Item> needed sizeof (Item)) was laid out with a member still a template-id; the failure was memoized, a derived class's own field sat at offset 0 over the base, and cmake/ctest aborted at exit (cmLinkImplItem, cmLinkItem.cxx)
---

# Class laid out during its own preparation loses its layout

pxx2 bisected this from the all-pxx ctest. `cmLinkImplItem::cmLinkImplItem ()
: cmLinkItem () {}` stored `CheckCMP0027 = false` at offset 0, on top of
the base's std::string String, instead of at 0x68. The static
NoLinkImplItem then double-freed at exit.

CxsPrepClass (cxx_sema.inc) resolved members in declaration order. For
cmLinkItem, the constructor `cmLinkItem (cmGeneratorTarget const *, ...)`
prepared cmGeneratorTarget. That class has `std::set<cmLinkItem> const &
GetUtilityItems () const;`, which instantiated _Rb_tree_node and
__aligned_membuf<cmLinkItem>, and that needs sizeof (cmLinkItem). At that
point the later member `std::string Feature` was still an unresolved
template-id. CxbClass0 failed and memoized the failure, so both
cmLinkItem and cmLinkImplItem were emitted unlaid-out, and the derived
struct had no base bytes.

CxsPrepClass now resolves the by-value fields, which make up the layout,
before signatures and pointer or reference members.

Test: cpp17/class_laid_out_through_a_pointer_cycle_during_its_preparation_keeps_its_fields.
The frozen 728ab5f08c compiler aborts on it (double free); it now matches g++.
