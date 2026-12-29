---
summary: "`generic function Conv<T>` beside a class with `generic function Conv<T>`: the call of the free one is `undefined variable (Conv_Integer)`"
type: bug
prio: 25
track: P
---

# A generic function and a generic method of one name clash

The class body is expanded first, and ExpandGenericMethodOf rewrites every bare
`specialize Conv<Integer>(5)` in the program (GenMethodUseAt accepts a use
without a dot, because the class's own methods may write it so). The free
routine's own sweep (SpecializeInlineGenericFuncUses) then finds no use left and
emits no body. fpc's tgenfunc12 is of this shape.

A bare use belongs to the method only inside a method body of that class.
The other way round, the free routine's sweep takes `o.specialize Conv<T>(x)`.
