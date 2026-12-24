---
summary: "a call through an interface ran the base class method when a descendant overrides it"
type: bug
prio: 75
track: P
---

# a call through an interface ran the base class method when a descendant overrides it

**Status: fixed 2026-12-24 (dupwt).** `TBase = class(TInterfacedObject, IFoo)` with a virtual method, a descendant that
overrides it without listing IFoo again: the call through IFoo ran TBase's method,
or crashed when that was abstract. No diagnostic. The method table was only built
for the class that lists the interface; a descendant that overrides a virtual
method behind it now gets its own (InheritIMTs), by virtual slot, so a method that
only has the same name takes nothing over.

Left: a class that lists the interface AGAIN with a new non-virtual method. fpc
decides by the static class at the assignment, our one-pointer interface value by
the class of the instance.

Tests: test_interface_call_runs_the_override, test_interface_over_an_abstract_method.
