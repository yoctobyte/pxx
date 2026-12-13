# bug: argument-dependent lookup skipped the namespaces of template arguments

cmake calls `find (args.begin (), args.end (), "--list-presets")`,
`for_each (l.cbegin () + 1, l.cend (), ...)` and `find_if (...)` unqualified,
over std::vector iterators. Each was "`find` was not declared". The
iterator is __gnu_cxx::__normal_iterator<T *, std::vector<T>>: its own
namespace is __gnu_cxx, and std is associated only through its template
argument std::vector ([basic.lookup.argdep]/2.2). CxsAdlCands' AddTypeNs
now adds the namespaces of a class specialization's type arguments.

cmComputeLinkDepends.cxx compiles now. cmCTest.cxx moves on to optional:613
(_Optional_payload::_M_engaged), and cmDebuggerBreakpointManager.cxx and
cmDebuggerAdapter.cxx to an ambiguous dap::Session::registerHandler.

Test: cpp17/adl_through_iterator_template_arguments.
