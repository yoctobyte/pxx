---
summary: "Result := a + (-b) in the binary minus was refused when the body of the unary one stood below; class operator TV<T>.Add was refused in mode delphi"
type: bug
prio: 65
track: P
---

# Result := a + (-b) in the binary minus was refused when the body of the unary one stood below; class operator TV<T>.Add was refused in mode delphi

**Status: fixed 2026-12-25 (dupwt).** DeclareClassOperatorsAhead reads the headers of the class operators that follow, as a unit interface does. The instances of a generic record's operators are put together behind the last one, and the rewrite of X<T>. knows the operator header.
