# bug: the injected class name was a non-dependent type

Inside a class template X, the bare name X (the parser's CtTySpecial(X, -1))
is the current instantiation. CtIsDependent counted it as non-dependent (an
empty argument list), so `using AllocatorBase<BumpPtrAllocatorImpl>
::Allocate;` inside llvm's BumpPtrAllocatorImpl<...> instantiated
AllocatorBase at parse time with the bare name as its argument; the
using-declared member template Allocate<T> belonged to that wrong instance
and `Alloc.Allocate<char> (n)` had no viable function (StringSaver.cpp:16,
FoldingSet.cpp:133, Allocator.h:440).

Test: cpp17/using_declaration_through_a_base_named_by_the_injected_name.
Full cpp17 row 318/318 with the change.
