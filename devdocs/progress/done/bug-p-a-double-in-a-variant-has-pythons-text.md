---
summary: "s := v with a Double in v gave 20.0 and 1e+20 (fpc 20 and 1E20); WriteLn(v:8) ignored the width and WriteLn of 1e20 printed garbage"
type: bug
prio: 65
track: P
---

# s := v with a Double in v gave 20.0 and 1e+20 (fpc 20 and 1E20); WriteLn(v:8) ignored the width and WriteLn of 1e20 printed garbage

**Status: fixed 2026-12-25 (dupwt).** VariantToStrPas uses PXXFloatText, which is also FloatToStr. WriteLn takes a Variant as its text. FloatToStr(1e-5) is 0.00001, not 1E-5.
