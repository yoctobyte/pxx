# bug: a default argument naming a function template-id does not convert through a constructor template

Blocks llvm lib/IR/Value.cpp (the call `stripPointerCastsAndOffsets<PSK_ZeroIndices> (this)`,
"no viable function for a call to `function_ref`"). Line 636 there:
`function_ref<void (const Value *)> Func = NoopCallback<StripKind>`.

Repro (needs llvm's STLFunctionalExtras.h; g++ prints 42):

    #include "llvm/ADT/STLFunctionalExtras.h"
    #include <cstdio>
    enum K { K0, K1 };
    int hits;
    template <K k> static void Noop(const int *) { hits += 1 + k; }
    static const int *strip1(const int *v, llvm::function_ref<void(const int *)> F = Noop<K1>) { F(v); return v; }
    template <K k> static const int *strip(const int *v, llvm::function_ref<void(const int *)> F = Noop<K1>) { F(v); return v; }
    int main() { int x = 4; strip<K1>(&x); strip<K0>(&x, [](const int *p) { hits += *p * 10; }); std::printf("%d\n", hits); }

What I found:
- the same `Noop<K1>` written as the argument works, and `= Plain` (a
  plain function) as the default works;
- CxsDefaults wraps the analysed default in a cnkCast (CtNIVal 7) that
  copies its type. `Noop<K1>` stays an overload set (CtNType < 0,
  CtNList >= 0), so the wrapper has no type, and the conversion to
  function_ref through `template <Callable> function_ref (Callable &&)`
  sees no argument type;
- tried: append a fresh copy (CxiNodeFresh) of the name, analysed in the
  parameter scope, then CxsConvert it to the parameter type. The error
  moves to the name ("at Noop") but the conversion still fails: CxsConvert
  of an overload-set name to a class through a constructor template does
  not do what CxoRow does for a written argument. Reverted.

Likely fix: give a function template-id whose explicit arguments name
one specialization a function type in sema ([over.over]), as a plain
function name gets, or run the default through the same conversion path
as a written argument.
