# bug: `for (auto [a, b] : r)` left the bound names an undeduced auto

CxsRangeFor rewrites a range-for into an iterator loop whose body declares
the loop variable from `*__begin`. For a structured binding that variable
is the whole `[a,b]`; the per-name declarations CpDeclareBindings adds
after it were dropped, so a use in an expression saw `auto`: llvm
FloatingPointMode.cpp:96 `(Mask & BitTest) == BitTest`, "invalid operands
to `&` (llvm::FPClassTest, auto)".

The binding declarations now follow the whole in the body's declaration.

Test: cpp17/range_for_structured_binding_names_are_typed.
