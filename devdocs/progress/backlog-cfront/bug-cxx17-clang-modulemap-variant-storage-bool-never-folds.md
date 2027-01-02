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

## 2026-12-31: reproduced standalone, cause found, not fixed

A 36-line model (g++ accepts it; reduced with a test that also requires
g++ to accept the file): /data/tmp/pxx-sdred/vr/r.cpp. The 12-alternative
`Decl` variant, `struct ModuleDecl { ...; std::vector<Decl> Decls; }`,
`TopLevelDecl = std::variant<ModuleDecl, ExternModuleDecl>`, `struct
ModuleMapFile { std::vector<TopLevelDecl> Decls; }`, a function defined
to return std::optional<ModuleMapFile>, and std::visit over a const Decl.
Without that function definition it compiles.

Instantiation stack at the first "unresolved name: _S_trivial_dtor"
(PXXDBG=cxe.fail plus an enter/leave probe in CxtInstantiateClass):

    optional<ModuleMapFile> > _Optional_base > vector<TopLevelDecl>
    > variant<ModuleDecl, ExternModuleDecl> > _Variant_base
    > is_trivially_destructible<ModuleDecl> > __is_destructible_impl
    > vector<Decl> > variant<12 Decl alternatives> > _Variant_base
    > _Move_assign_base ... > _Variant_storage<n5886, ...>

So _Traits<12 types>::_S_trivial_dtor is asked while
is_trivially_destructible<ModuleDecl> is still being worked out (a
cycle g++ never enters: instantiating vector<Decl> does not need the
variant). The value argument stays a node (key `n5886`), no partial
specialization <true,...>/<false,...> matches, and the instance of the
undefined primary is kept for good.

Where the variant comes from inside vector<Decl>: CxtTypeKeyS's ctkSpecial
arm calls CxtInstantiateClass just to key a type argument ("the class
instance it names"), so keying vector's argument instantiated the whole
variant early. Fix directions: key a ctkSpecial argument without
instantiating it (find an existing instance; CxtNoteEarly already keys
`S<decl><args>` before an instance exists), or do not keep an instance
whose value argument did not fold for a cycle (redo it when asked again,
as 2fc9eabcf4 does for layouts). Both are broad; parked here.

## 2027-01-01: keying without instantiating is not enough

Tried: CxtTypeKeyS's ctkSpecial arm takes CxtFindInstance (an existing
instance only) and otherwise the early `S<decl><args>` key. The 36-line
model still fails the same way, so the variant is also instantiated early
on another path (not only to key vector<Decl>'s argument). Next: the
enter/leave probe in CxtInstantiateClass again, with this change in, to
see the new path.

## 2027-01-02: the path, from a stack dump; 2c9624737b does not fix it

2c9624737b (CxtFindInstance keys without instantiating) leaves the 36-line
model failing the same way. A Dump_Stack at the first _Variant_storage made
with an unfolded first argument (classes being instantiated then:
__is_destructible_impl, _Move_assign_base, _Copy_ctor_base), innermost
first, abridged:

    CxtInstantiateClass <- CxtClassOf <- CxtCloneMembers (5072)
    <- CxtInstantiateClass0 (5772) <- ... CxtSubstType ... (several levels)
    <- CxtInstantiateClass <- CxtTypeKeyS (ctkSpecial arm, 3937)
    <- CxtArgsKeyS <- CxtInstantiateClass0 (5586: computing the instance's
       own key) <- CxtInstantiateClass <- CxtSubstType <- CxtCompleteArgs
    <- CxtInstantiateClass0 <- CxsResolveT <- CxsPrepClass

So the early variant comes from computing an instance's OWN key: the
ctkSpecial arm of CxtTypeKeyS instantiates a type argument so that every
spelling of one type gets the same key. It is not a find (that is the
path 2c9624737b changed). Keying that argument without instantiating needs
a canonical key that equals the one its instance would give. That is what
the 2027-01-01 attempt lacked, and why it moved the failure instead.

## 2027-01-02 (later): three eager paths, each removal exposes the next

Probe: a name stack of CxtInstantiateClass plus Dump_Stack at the first
`_Variant_storage` whose key starts `class:2:n` (the unfolded
_S_trivial_dtor). Experiments, each switched by an environment variable
in a debug build (not landed):

1. As found before: CxtInstantiateClass0 keying its own arguments
   (CxtTypeKeyS, ctkSpecial arm) instantiates vector<Decl>'s argument.
   Taking CxtFindInstance there, otherwise the early `S<decl><args>` key:
   the path moves to 2.
2. CxtCompleteArgs → a default argument → CxtMemberType (the ctkSpecial
   branch after the decltype one: a member typedef that names a
   template-id is instantiated at once): `__alloc_traits<allocator<
   variant<...>>>`'s value_type instantiated variant<ModuleDecl,
   ExternModuleDecl>. Taking CxtFindInstance there too: the path moves to 3
   (with 2 alone, it goes through vector → allocator → variant instead).
3. CxsPrepClass: `decltype (declval<ModuleDecl &>().~ModuleDecl ())` in
   __is_destructible_impl prepares ModuleDecl, which prepares every
   member's type and every member function's signature, recursively
   (CxsResolveT instantiates each template-id it meets and prepares the
   instance): ModuleDecl → vector<Decl> → ... → variant<12>, which needs
   is_trivially_destructible<ModuleDecl>, still being worked out.

So the cause is general eagerness: a class is "prepared" by resolving
and instantiating everything its members and signatures name, where C++
instantiates a class only when it must be complete. Fixing it means
lazy preparation (signatures resolved on first use), which is broad and
touches every C++ corpus; or breaking the cycle at the value: an
instance whose value argument did not fold only because a class it needs
is mid-instantiation is not memoized, and that not-memoized state goes up
to each instance that took it as a base (like CxbSawCloning for layouts).
Neither was tried past the probe. Model: /data/tmp/pxx-sdred/vr/r.cpp.

## 2027-01-02: lazy class preparation alone does not fix it (nor GlobalISel)

Tried: CxsPrepClass split in two. A class met while another one is
prepared got only its layout (bases, fields). Its member signatures
waited until it was prepared itself, with traits, overload resolution,
constexpr calls and function bodies always asking for the full
preparation. The 36-line model and the GlobalISel pair repro
(bug-cxx17-pair-implicitly-convertible-value-undeclared-in-tablegen-globalisel,
whose stack at the error has the same shape: is_convertible →
CxsResolveT → CxsPrepClass → instantiation → _ImplicitlyConvertiblePair
re-entered) still fail the same way. Instantiation itself is eager too
(CxtCloneMembers → CxtClassOf instantiates member types), so laziness has
to start there. Reverted; not landed.
