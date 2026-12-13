# bug: a block-scope static of class type undeclared in a lambda's body

`static const cm::string_view prop_names[] = {...};` read through
std::begin in a captureless lambda (cmake's
cmSetSourceFilesPropertiesCommand.cxx): "undeclared identifier
'l80768_prop_names'". A lambda body is a C function of its own. Statics with
a constant initializer were already at file scope; the guarded ones (a
constructor to run) and arrays of class objects were declared in the
function. Arrays of class objects were also constructed on every call,
with no guard.

Now both are declared at file scope (the local name is unique) with their
guard, and initialized once when control first passes them.

Test: cpp17/block_static_objects_seen_by_lambdas_and_built_once.
