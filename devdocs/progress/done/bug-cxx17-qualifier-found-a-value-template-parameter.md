# bug: `Align::Of<T> ()` inside `template <int Align, ...>` -- "`Align` is not a namespace or class"

A name before `::` finds only namespaces, types and templates
([basic.lookup.qual]/1). CpParseQualifier already looked past variables,
parameters, fields, functions and enumerators of that name; a non-type
template parameter (cdkTValueParm) was not in the list, so llvm
TrailingObjects.h:153 (`TrailingObjectsImpl<int Align, ...>` calling
`Align::Of<NextTy> ()`, llvm::Align) failed in TrieRawHashMap.cpp.

Test: cpp17/qualifier_skips_a_value_template_parameter.
