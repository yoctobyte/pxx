---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a nested braced element was assumed to convert to E, so the initializer-list constructor won where it is not viable
---

CxoListIcs0 judged the initializer-list constructor viable when every
element converts to E, but skipped nested braced elements outright. For
llvm StringMapTest's `std::vector<StringRef> Expected{{"A", "B", "C",
"D"}}` that chose vector (initializer_list<StringRef>) of one StringRef
built from four strings: "no viable function for a call to StringRef".
[over.match.list] makes that phase not viable, and the inner list becomes
the argument of vector (initializer_list<StringRef>) in the second.

A nested braced element to a class E now has to fit one of E's
constructors (CxoListIcs0 on it, CxoListFitsCtor for a class). A scalar E
keeps the old answer, as its elements are not analysed yet at that point.

Test: cpp17/initializer_list_constructor_is_skipped_when_a_nested_braced_element_fits_no_constructor.
