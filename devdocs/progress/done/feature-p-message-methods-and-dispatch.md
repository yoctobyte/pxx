---
summary: "procedure X(var m); message 5; with Dispatch and DefaultHandler"
type: feature
prio: 45
track: P
---

# Message methods

**Status: done 2026-12-25 (dupwt).** `message N` on a method,
`TObject.Dispatch`, `TObject.DefaultHandler`, overrides of both, and a bare
`inherited` that reaches the ancestor's method for the same number (whatever
its name) or DefaultHandler. No VMT slot in classes that use none of it: the
(number, code) pairs and the two hooks sit in the extended class data block
(EXT_SLOT_DEFHANDLER, EXT_SLOT_DISPATCH, then the pairs), which only such
classes and their descendants have.

Open: `message 'text'` with DispatchStr is refused by name.
