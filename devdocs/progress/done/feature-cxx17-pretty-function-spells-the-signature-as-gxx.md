---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: __PRETTY_FUNCTION__ in C++ was the bare function name; it is now g++'s spelling (return type, qualified name, parameters, [with P = arg; ...]), which llvm getTypeName<T> parses
---

# __PRETTY_FUNCTION__ spells the signature as g++ does

llvm TypeName.h's getTypeName<T> () reads T out of `__PRETTY_FUNCTION__`'s
`[with DesiredTypeName = ...]` part. It names passes (PassInfoMixin::name),
and unittests/Support TypeNameTest.Names tests it. pxx gave the bare
function name (`getTypeName`). `Name.find (Key)` was npos, and
`substr (npos)` threw out of the test.

compiler/cxx_sema.inc CxsPrettyFunction now produces g++'s form:

    const char* ns::name() [with D = int]
    static const char* ns::C<A, N>::m() [with A = char; int N = 3]
    const char* ns::C<A, N>::k(long int, unsigned int) const [with A = short int; int N = -1]
    {anonymous}::N1::S1           (getTypeName's result)

It writes `static ` for a static member, then the return type (none for
a constructor, destructor or conversion). The scopes follow: an unnamed
namespace is `{anonymous}`, the function's own class instance is written
with its template's parameter names, and a local class is prefixed with
its function's signature. Then the parameters, ` const` for a const
member, and the enclosing class instances' and the function template's
arguments. Inside `[with ...]` the function's own namespaces are left
off (`D = S` in ns::name), as g++ does. Builtins use g++'s names (`long
int`, `long unsigned int`, `short int`). `__func__` and `__FUNCTION__`
are unchanged.

Not covered: g++'s typedef notes (`; std::string_view =
std::basic_string_view<char>` for a typedef in the signature) are not
emitted. getTypeName returns llvm::StringRef, a class, so it does not
need them.

Test: test/cpp17/pretty_function_spells_the_signature_and_template_arguments_as_gxx.
The published compiler fails on it. llvm TypeNameTest.Names passes.
