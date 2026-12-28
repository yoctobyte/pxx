---
summary: "const H = TDateTime(1) / 24 was refused; Single(0.5) too"
type: bug
prio: 40
track: P
---

# const H = TDateTime(1) / 24 was refused; Single(0.5) too

**Status: fixed 2026-12-28 (dupwt).** A cast to a real type by any name is a real operand of a constant (RealTypeNamed); Single rounds. A program whose only real is Double(1) pulls in the float writer.
