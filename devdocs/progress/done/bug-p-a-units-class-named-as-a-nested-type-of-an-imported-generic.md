---
summary: "A class declared after an instance of a generic with a nested class of the same name: its calls ran the nested class's methods, without a word"
type: bug
prio: 60
track: P
status: done
---
# A class named as a nested type of a generic

`TB = specialize TBox<Integer>; TC = class ...` where TBox nests a TC. The nested class gave up
its bare name for the later one (AddClassLikeType), but its methods stayed `TC.Push`, so the
bodies of the later TC bound to them: `c.Top` printed a pointer, or `unresolved forward: TC.Push`.
Its methods take the qualified name as well now (ProcRename in symtab.inc).

Test: `test_class_named_as_a_nested_class_of_an_instance`.
