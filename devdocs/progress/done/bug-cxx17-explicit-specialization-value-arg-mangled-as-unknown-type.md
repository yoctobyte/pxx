# bug: an explicit specialization's value argument mangled with type `?`

llvm MathExtras.h:

    template <size_t kValue> constexpr size_t CTLog2() { return 1 + CTLog2<kValue / 2>(); }
    template <> constexpr size_t CTLog2<1>() { return 0; }

CTLog2<2> calls CTLog2<1>, which CxtSpecialize resolves to the explicit
specialization (CxtExplicitSpecOfType). That declaration keeps its written
arguments, and the written `1` has no type (CtAType -1), so the bridge
mangled it as `L?1E`: `_ZN4llvm6CTLog2IL?1EEEmv`. The C back end read
`EEEmv` as a stray token (llvm YAMLTraits.cpp, "stray token at top level
(not a declaration): 'EEEmv'"). When a written value argument has no type,
the specialization now takes the completed arguments it matched under (the
same values, typed by their parameters). The symbols match g++'s
(_Z6CTLog2ILm1EEmv).

Test: cpp17/explicit_specialization_value_argument_mangles_its_type.
