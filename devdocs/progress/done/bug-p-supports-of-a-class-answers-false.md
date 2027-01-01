---
summary: "Supports(TFoo, IBar) answered False for a class that implements IBar; a GUID expression, the statement form and SysUtils.Supports were refused"
type: bug
prio: 75
track: P
status: done
---
# Supports of a class answers False

The compiler expands `Supports(x, IFoo)` as `x is IFoo` and took a class for an object. It
now asks the type information of the class (`__pxxClassHasInterface`, and a copy of it in SysUtils, because the pin has an older builtin unit). SysUtils declares the
routines for everything else; `Supports(x, IFoo ...)` in an expression is still expanded.

In v458 and before. Fixed 2027-01-01. Test: `test/test_supports_of_classes_and_guids.pas`
(compared with fpc).
