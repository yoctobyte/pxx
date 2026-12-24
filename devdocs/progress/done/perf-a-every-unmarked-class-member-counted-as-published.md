---
summary: "A class member without a visibility keyword was published, and its method kept"
type: bug
prio: 60
track: A
---

# A class member without a visibility keyword was published, and its method kept

**Status: fixed 2026-12-24 (dupwt).** fpc publishes the implicit first section only for a class declared under $M+ and its descendants. Here every class did, and the RTTI row of each such method kept its body: CreateFmt of Exception held Format and the float printing in every program that uses SysUtils. $M and $TYPEINFO are tracked now, IFOPT M answers, and TPersistent is declared under $M+. IntToStr with unit SysUtils: code 50284 -> 18807 bytes. A class that relied on the old default needs $M+ or a published section, as in fpc. Test: test/test_unmarked_members_are_published_under_m_plus_only.pas (= fpc).
