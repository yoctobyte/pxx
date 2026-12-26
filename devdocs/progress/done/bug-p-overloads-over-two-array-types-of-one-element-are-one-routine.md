---
summary: "Mul(const m: TMatrix) and Mul(const v: TVector), both arrays of Integer, were one routine: the later body took both, and a call of the first read past the vector or used the wrong algorithm, silently"
type: bug
prio: 90
track: P
---

# Mul(const m: TMatrix) and Mul(const v: TVector), both arrays of Integer, were one routine: the later body took both, and a call of the first read past the vector or used the wrong algorithm, silently

**Status: fixed 2026-12-25 (dupwt).** A parameter now records its named array type (ProcParamArrAi); FindProcOverloadRec, the interface and override matching and the ranking of overloads (ArrArgFit) compare size, bounds, depth and rows. Left open: bug-p-the-address-of-an-overload-ignores-the-array-types-of-the-target.
