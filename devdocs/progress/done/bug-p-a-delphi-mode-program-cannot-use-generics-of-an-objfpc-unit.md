---
summary: "{$mode delphi} program: TFPGList<Integer> and every other generic of an objfpc-mode unit was 'unknown type'"
type: bug
prio: 50
track: P
status: done
---
# A Delphi-mode program cannot use generics of an objfpc unit

The bare `Name<Args>` was understood when the unit that declares the generic is in Delphi mode, not
when the file that uses it is. Either is enough now, as in fpc. So `uses fgl` works from Delphi
mode. In fgl an internal record was named TItem, which hid a program's own TItem given as the
argument; it has another name now.

Found by a small program compared with fpc, 2027-01-01. Test:
`test_delphi_mode_uses_objfpc_generics`.
