# bug: a declared function named like an atomic builtin was taken for the builtin

libstdc++ ext/atomicity.h defines `inline void __atomic_add_single
(_Atomic_word *, int)` in __gnu_cxx. The parser turned every `__atomic_...(`
and `__sync_...(` call into a cnkBuiltinCall, so the function was never
emitted, and cmake cmGeneratedFileStream.cxx failed at the C stage: "call to
undeclared function: __atomic_add_single". Such a name is now a builtin only
when lookup finds no declaration of it. gcc's real builtins
(__atomic_fetch_add, ...) are declared nowhere, so they are unchanged.

Test: cpp17/declared_atomic_named_function_is_a_call.
