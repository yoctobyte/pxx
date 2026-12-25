# bug: several alignas, or alignas(Ts...), lose the alignment

    template <typename T, typename... Ts> struct AU2 { alignas(T) alignas(Ts...) char buffer[8]; };
    alignof (AU2<char, Rep>)     // g++ 8, pxx 1 (Rep holds a pointer)
    alignof (AU2<Big[4], char>)  // g++ 8, pxx 1

[dcl.align]/5: the strictest of all alignment-specifiers applies, and a
pack expansion `alignas(Ts...)` gives one per element. CpSkipAttributes
(cxx_parse.inc, the `alignas` branch) keeps CpLastAlign = the larger of
two only when both are integer literals, else the LAST one; and it skips
the `...` (CpAccept), so the pack operand is evaluated as one type.

A wrong layout, silently (sizes differ from g++'s; a struct holding such
a buffer is smaller). llvm's AlignedCharArrayUnion uses `alignas (Align)`
with Align = std::max ({alignof (T), alignof (Ts)...}) and is right; other
code (older llvm, abseil-style storage) uses the form above.

Fix sketch: keep a list of alignas operands (or a max node) and let the
layout take the maximum; expand a pack operand at instantiation.

Found by claude-cxx, 2026-12-25.
