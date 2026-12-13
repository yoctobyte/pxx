# bug: a friend function template defined in a non-template class was analysed as plain code

llvm VersionTuple.h:

    template <typename HasherT, llvm::endianness Endianness>
    friend void addHash(HashBuilder<HasherT, Endianness> &HBuilder,
                        const VersionTuple &VT) {
      HBuilder.add(VT.Major, VT.Minor, VT.Subminor, VT.Build);
    }

The friend is declared into the namespace (CpParseTemplateDecl makes it a
namespace function template), so its template-parameter scope is not on its
scope chain; CxsIsTemplated walked that chain, found no template scope,
and the pattern's body was analysed with HBuilder a dependent
HashBuilder<...>: "member access on a non-class" (VersionTuple.cpp,
YAMLTraits.cpp). A friend function with template parameters of its own
(CtDTParams) that is not an instance now counts as templated; its
instances are analysed and emitted as before.

Test: cpp17/friend_function_template_defined_in_a_class.
