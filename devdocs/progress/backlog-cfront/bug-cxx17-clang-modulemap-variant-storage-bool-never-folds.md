# clang ModuleMap.cpp: std::variant's _Variant_storage<_S_trivial_dtor, ...> stays undefined

Found 2026-12-28 by the clang census (census5f), at 0a96ad358c; the same on
e6830623e5, so not a regression of the layout changes landed in 628dd83785.

    clang/lib/Lex/ModuleMap.cpp
    /usr/include/c++/15/variant:1675: C++: `variant` has no member `_M_valid`
    in bool std::variant<...>::valueless_by_exception() const,
    used by std::visit (llvm::makeVisitor of 12 lambdas, a const variant),
    used by clang::ModuleMapLoader::handleModuleDecl

The variant is clang/include/clang/Lex/ModuleMapFile.h's

    using Decl = std::variant<struct RequiresDecl, struct HeaderDecl, ...,
                              struct ConflictDecl>;   // 12 alternatives

declared through elaborated type specifiers before their definitions;
ModuleDecl holds a `std::vector<Decl>`.

## What a probe showed

The variant instance's base chain (_Variant_base, _Move_assign_base,
_Copy_assign_base, _Move_ctor_base, _Copy_ctor_base) is all defined; its
last link, `_Variant_storage<B, RequiresDecl, ..., ConflictDecl>`, is an
instance of the primary template, which libstdc++ only declares
(def=FALSE, no bases, no members). B, its first argument, is a value
argument still unfolded: the node is the name `_S_trivial_dtor`
(`_Traits<_Types...>::_S_trivial_dtor`, a static constexpr bool,
`(is_trivially_destructible_v<_Types> && ...)`). So the partial
specializations `<false, ...>` and `<true, ...>` never matched.

Likely: the instance was made while the alternatives were incomplete
(ModuleDecl's `std::vector<Decl>` member, inside ModuleDecl's own
definition), the trait did not fold then, and the instance was never
remade once they were complete.

## Models that did NOT reproduce (all = g++)

- a variant of three structs declared in the template argument list, one
  holding a `std::vector<Decl>`, visited with a generic lambda
- the same with 12 alternatives, a forward-declared one, llvm's
  `detail::Visitor` overload set (makeVisitor) and a const variant
- alternatives with bitfields and `std::optional<int64_t>`

Next step: reduce from the preprocessed unit (u1.py DUMPC=1 / --dump-cpp),
or print where the `_Variant_storage` instance is first made (CxtInstantiateClass
with name `_Variant_storage` and an unfolded first argument).
