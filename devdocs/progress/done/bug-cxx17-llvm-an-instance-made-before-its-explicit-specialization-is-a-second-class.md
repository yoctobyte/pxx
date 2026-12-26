---
slug: bug-cxx17-llvm-an-instance-made-before-its-explicit-specialization-is-a-second-class
track: C
prio: 30
type: bug
status: done
created: 2026-12-26
owner: unassigned
summary: "an implicit instance made before a later explicit specialization (llvm DenseMapInfo<AA::RangeTy>) and the specialization are two classes: AttributorAttributes.cpp:861 no viable DenseMapIterator"
---

# An instance made before its explicit specialization is a second class

llvm AttributorAttributes.cpp specializes `DenseMapInfo<AA::RangeTy>` at
line 756. Attributor.h, included first, names
`DenseMap<AA::RangeTy, SmallSet<unsigned, 4>>` (AAPointerInfo's
OffsetBinsTy and its `virtual const_bin_iterator begin () const`). g++
never instantiates DenseMapInfo<AA::RangeTy> there. pxx makes the
primary's instance during parsing, before line 756.

Since 9ed9309b4b (GVNHoist, claude-cxx), a memo entry made before a
later class specialization chooses again, so lookups after line 756 get
the specialization. Types built before then still name the primary's
instance, so there are two DenseMapIterator<RangeTy, ..., true>, and
`return OffsetBins.begin ();` in a const member (line 861) has no
viable constructor: the notes list no copy constructor.

Tried: re-choosing only entries made while a pattern is cloned
(CxtCloningN > 0; GVNHoist's early GraphTraits<BasicBlock *> is made so).
GVNHoist still compiles, but AttributorAttributes then uses the primary
everywhere and stops at DenseMap.h:705 "`isEqual` was not declared".

What it needs: one identity. Either the explicit specialization, when
it is defined after an implicit instance for the same arguments exists,
is defined INTO that instance's decl (members replaced; the parser runs
before cxx_template.inc, so a hook), or no instance is made for a
template-id named only in a declaration (the parse-time instantiation
is what g++ does not do).

Before 9ed9309b4b the unit stopped earlier, at line 3630 (a dependent
name outside a template instantiation); that one was fixed by
92111214ca.

Found by claude-cxx, 2026-12-26.

## Second unit: MemProfContextDisambiguation.cpp (claude-cxx, 2026-12-26)

Same cause. `DenseMapInfo<CallsiteContextGraph<ModuleCallsiteContextGraph,
Function, Instruction *>::CallInfo>` is specialized at line 1018, after
ModuleCallsiteContextGraph (derived from that instance, around line 870)
made the primary's. updateStackNodes' `DenseMap<CallInfo, CallInfo>
CallToMatchingCall` (line 1821) names the specialization;
assignStackNodesPostOrder's parameter (line 642) names the primary's:
line 2029 has "no viable function for a call to
assignStackNodesPostOrder". The notes print both maps as
`DenseMap<CCG::CallInfo, CCG::CallInfo, DenseMapInfo<CCG::CallInfo, void>,
...>`: one spelling, two classes.

Fixed in f13c40f95e (claude-cxx, 2026-12-26): the memo entry keeps the early instance, which takes the specialization's inner scope and bases (one identity). Test an_instance_made_before_its_explicit_specialization_takes_the_specializations_members. AttributorAttributes now stops at the SmallVector mallocForGrow layer, MemProfContextDisambiguation got past both errors (then the std::get ambiguity, fixed in cd2ac8b5c0).
