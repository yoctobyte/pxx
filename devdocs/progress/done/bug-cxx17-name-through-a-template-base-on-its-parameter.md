# bug: a base's member type not found through `template <class P> struct E : P`

llvm's `class OverlayFileSystem : public RTTIExtends<OverlayFileSystem,
FileSystem>` declares `printImpl(raw_ostream &, PrintType, unsigned)`, with
PrintType a member enum of FileSystem; RTTIExtends<This, Parent, ...>
derives from Parent. The parser searches a specialization that is not
instantiated yet through its primary template (CpLookupBases), but skipped a
base that is one of the primary's own type parameters, so PrintType was no
type: "expected a parameter type" / "expected `)`" (VirtualFileSystem.h:446,
5 LLVMSupport units).

CpLookupBases now keeps a stack of the argument lists of the
specializations whose primaries stand in, and maps a type-parameter base to
its argument, outwards through parameters (E2<P> : E<P>), then searches that
class or specialization. Pack bases (ParentTs...) are not mapped.

The llvm units still stop earlier at Error.h:414 until frank's isA fix
(e85d4307fa) lands; recheck then.

Test: cpp17/member_type_through_a_template_base_on_its_parameter.

## Two specializations of one template on a path

`Tracing : RTTIExtends<Tracing, Proxy>`, `Proxy : RTTIExtends<Proxy, FS>`
(llvm VirtualFileSystem.h:1207, 5 units): CpLookupBases searched each
scope once per lookup, so RTTIExtends's primary was skipped on the second
visit, for other arguments. The visited mark now also records the
specialization arguments it was searched for.
Test: cpp17/member_type_through_two_specializations_of_one_template_base.
