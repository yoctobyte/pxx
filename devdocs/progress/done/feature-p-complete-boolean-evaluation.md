---
summary: "B+ / BOOLEVAL ON: `and` and `or` evaluate both sides"
type: feature
prio: 30
track: P
---

# B+ / BOOLEVAL ON: `and` and `or` evaluate both sides

**Status: done 2026-12-28 (dupwt).** It was a warning. The switch travels with the token (TOKN_BOOLEVAL in TokNChecks), the parser marks the operator (ASTQChk) and the short circuit is left out for it.
