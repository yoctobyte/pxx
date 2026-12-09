---
slug: bug-cpp17-local-scope-mangling-recursed-through-the-return-type
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: naming an entity local to a function built the function's whole type, return type included. With a deduced return type that is the function's own local class or closure (auto adder(int k) { return [k](int x) { return x + k; }; }), naming the closure needed the function's local scope, which needed the closure: infinite recursion, a stack overflow (reported by pxx2). A non-template function's encoding has no return type, so the local scope now uses its parameters with a void return; a template specialization uses its pattern's type. Row cxx_template covers it."
status: done
---

# Local-scope mangling recursed through the return type

Reported by pxx2 once frank-user's auto return deduction and pxx2's lambdas are in:

    static auto adder(int k) { return [k](int x) { return x + k; }; }

The backtrace went CxbType -> CxbDeclName -> CxbScopeName -> CxbType, forever. `CxbScopeName` built the local scope (`Z <encoding> E`) with `CxbType(CtDType[f])`. Its return type is the closure, which is local to `f`, and naming it needs the scope being built.

## Fix

`CxbLocalFnType(f)` gives the type the local scope encodes. For a template specialization that is the pattern's type, as `CxbSymbol` uses, which writes the return type and is never the deduced closure. For anything else it is the parameters with a void return: the encoding of a non-template function has no return type, so nothing changes in the symbols.

## Test

Row `cxx_template`: `auto mk(int k) { struct L { int v; int get(); }; return L{k}; }` with mk's type returning its own local L. `L::get` gives `_ZZ2mkiEN1L3getEv`, as g++ emits. With the previous bridge the test program crashes with a segfault (stack overflow). Built with fpc and pxx; abi_bridge, abi_mangle and the other rows are unchanged.
