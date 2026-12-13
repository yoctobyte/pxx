# bug: `D (...) : B (...)` with a base B<...> was "a mem-initializer names a non-class"

Inside D, whose base is a specialization of template B, the bare name B is
that base's injected class name. Lookup found it through B's primary (the
pattern class), so the mem-initializer named the dependent pattern, not the
base: llvm's `template <> class parser<bool> : public basic_parser<bool>`
with `parser (Option &O) : basic_parser (O) {}` (CommandLine.h:948, 976,
1087) and `BinaryStreamRef::BinaryStreamRef (...) : BinaryStreamRefBase
(Stream)` (BinaryStreamRef.cpp:63), 6 LLVMSupport units.

A mem-initializer whose name maps to a template (CpTemplateOf) that one of
the class's bases specializes now names that base (CpBaseOfTemplate, which
also accepts a base already instantiated). Recheck the llvm units once
frank's isA fix (e85d4307fa) lands: they stop at Error.h:414 first.

Test: cpp17/mem_initializer_names_a_template_base_by_its_injected_name.
