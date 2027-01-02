---
summary: "Pascal, Delphi mode: `type TGen<T> = class ...; T = Byte; var g: TGen<T>;` is refused (\"unknown type: specialize\")"
type: bug
prio: 20
track: P
status: open
---
# A type named like a generic's parameter is refused as its argument

The rewrite of `TGen<T>` takes an argument spelled like a parameter of the
template (or of any template in the source) for that parameter, and leaves the
group for the specialization of an enclosing generic (pasparser_generic.inc,
`isParamForm`). Outside every generic it is an ordinary type. An alias helps:
`type TGT = TGen<T>` works, and so does any other name for the type. Loud.
