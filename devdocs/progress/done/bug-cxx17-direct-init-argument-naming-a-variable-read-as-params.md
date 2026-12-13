# bug: `T x (U (), v)` read as a function declaration

cmake cmQtAutoGenInitializer.cxx:

    std::pair<IntegerVersion, unsigned int> res(
      IntegerVersion(),
      toUInt(target->GetLinkInterfaceDependentStringProperty("QT_MAJOR_VERSION", "")));

`IntegerVersion ()` can start a parameter-declaration (a parameter of
function type), so CpParenStartsParams took the parentheses for a parameter
list, and `toUInt`, a lambda, was "expected a parameter type". A parameter
starts with its type, so an element that starts with a name lookup finds as
a value (variable, parameter, enumerator, function) makes the parentheses
an initializer ([dcl.ambig.res]), as an element starting with a literal or
a brace already did.

The unit now stops at :2204, an ambiguous RunSingleCommand (frank's
overload group).

Test: cpp17/direct_init_whose_argument_names_a_variable.
