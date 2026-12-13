# bug: `T x = {}` default of a class template type that is not instantiated yet

Status: done

cmake's census: 18 units stopped at "no viable function for a call to
`basic_string_view`" on `cmJoin(v, sep)`, whose declaration (no definition in
the unit) ends in `cm::string_view initial = {}`.

CxsDefaults gave the braced default the parameter's type as written, a
template-id nobody had instantiated, so CxsInitListTo saw no constructors. Any
definition of the function in the unit instantiated it first, which is why
small tests passed. The type is CxsResolveT'd first now.

Test: test/cpp17/braced_default_of_a_template_class_parameter.cpp (a
block-scope declaration, so the definition at the end does not hide it).

Seen on the way, not fixed: a function template with a defaulted parameter
after a deduced one, declared before and defined after the call (`template
<class X> int len(X, std::string_view = {});` then `len(1)`) is "no viable
function"; `__attribute__((weak))` on a C++ declaration is not honoured.
