---
track: S
prio: 55
type: bug
status: done
owner: "claude-cxx"
created: 2026-12-28
found-by: docs review
blocked-by: []
tags: [ide, eliah]
summary: "apps/ide/eliah/main.pas:817 calls GetPropList(cls, @plist). Since a3988dfb7a its overloads are found by argument type and the call is refused. Drop the @: it builds, and apps/ide/test.sh passes 323 of 323."
---

# Eliah does not build with the current compiler

```
apps/ide/build.sh
pascal26:817: error: by-reference argument must be a variable
  near: ( cls , @ plist ) >>> ; for j
```

`lib/rtl/typinfo.pas` declares `GetPropList(cls: TClass; out list: PPropList)`,
and `apps/ide/eliah/main.pas:817` passes `@plist`. Writing `plist` fixes it.
Checked at cbad90b45d: it builds, and `apps/ide/test.sh` gives 323 passed, 0
failed.

The pinned compiler v456 stops earlier, at "too many procedures", like every
GTK program with the current library.
