---
summary: "mode Delphi: function T.F; begin ... end; without parameters and result type"
type: feature
prio: 45
track: P
---

# A Delphi body may leave its header out

**Status: done 2026-12-25 (dupwt).** In mode Delphi a method body, or that of a
routine declared `forward` or in the interface section, may be just
`function T.F;`. The tokens of declared headers are kept (NoteDeclHeader) and
spliced into such a body (FillDeclHeader), so everything behind it sees the
full header. An overloaded name is left alone, as in fpc.
