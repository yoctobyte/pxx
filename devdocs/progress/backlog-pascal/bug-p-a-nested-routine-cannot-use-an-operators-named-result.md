---
summary: "operator + (a, b: T) r: T; with a nested routine that writes r is refused: undefined variable (r)"
type: bug
prio: 20
track: P
---

Found while fixing bug-p-two-operators-the-first-with-a-nested-routine-are-refused.
The name is an alias bound while the operator's own body is parsed
(OpResultAlias); a nested routine is lifted and parsed elsewhere. In a nested
function, `Result` is its own, so replacing the name by Result is not enough.
