# bug: a trailing return type's parameter "not declared" in a lambda body

`std::map<P*, V>::count(p)` or `std::begin(v)` called in a lambda body:
"`__x` was not declared" (stl_map.h) or "`__cont` was not declared"
(range_access.h). 5 cmake units (cmExportSet, cmInstallTargetGenerator,
cmQtAutoMocUic, cmCTestMultiProcessHandler, cmSetSourceFilesPropertiesCommand).

Cause: deducing a function template's trailing `decltype(... x ...)`
clones its parameters into a fresh function scope under the namespace.
CxsOuterLocal, inside a closure, called every block/function-scope local
outside the lambda's own scope an outer local to capture, that clone too.
An outer local's scope must enclose the lambda's; now it has to.

Test: cpp17/trailing_return_parameter_deduced_in_a_lambda.
