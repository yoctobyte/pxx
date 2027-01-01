---
summary: "`var r: UnitA.TRec` was UnitB's TRec when UnitB, used later, declares one too; so were enumerations, arrays, short strings and aliases, and `c := UnitA.TClass`"
type: bug
prio: 65
track: P
status: done
---
# A unit-qualified type is the nearest one of its name

The qualifier was stripped and the bare name looked up; only class variables kept the unit. Where
both types had the fields used, nothing was said.

`Next` now takes `U.T` as one name when T is a type U declares (TakeQualifiedType in symtab.inc).
If the program knows more than one T the name is `U&T`, in the token too, and FindUClass,
FindUClassNonRecord, FindTypeAlias, FindEnumType and FindArrayType look it up as unit U sees it.

With it: `class(U.TBase)`, `class of U.T`, `array[U.TEnum]`, `is system.TObject`, `SizeOf(U.T.TNested)`,
`class(Generics.Collections.TList<T>)` and an alias of such an instance, all refused or wrong before.

Tests: `test_unit_qualified_types`, `test_same_names_in_two_units`, `test_unit_qualified_classes`,
`test_dotted_unit_qualified_generics`.
