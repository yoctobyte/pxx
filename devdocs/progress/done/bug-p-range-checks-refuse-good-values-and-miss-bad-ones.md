---
summary: "under {$R+} `New(p)` with p: ^1..10 raised at once, a named array type checked its elements against the index range, `for x in aSet` raised past the last member"
type: bug
prio: 80
track: P
---

# under {$R+} `New(p)` with p: ^1..10 raised at once, a named array type checked its elements against the index range, `for x in aSet` raised past the last member

**Status: fixed 2026-12-25 (dupwt).** The address of a pointer was compared with the bounds of what it points at. ArrType now keeps the bounds of the element. New checks, as in fpc: s[k] of a string outside 1..Length, elements and pointees of a subrange type, Succ and Pred of an enum past the end. Stricter than fpc on purpose: a[TDay(k)] is checked too. Open: p of a NAMED pointer type `PS = ^TS`, elements of fields.
