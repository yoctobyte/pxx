# bug: a braced list was no initializer_list once an instance existed

`for (auto x : { a, b })` and `auto l = { a, b }` look up
std::initializer_list by name in std. Each initializer_list<E> instance is a
class named initializer_list declared in std, and the lookup answers with
the latest declaration: once <vector>, <bitset> and <limits> had made one,
the template was not found, the list kept no initializer_list type, and a
range-for fell back to begin(range) by argument-dependent lookup. cmake's
`namespace cm { using std::begin; }` then made that fail: "`begin` was not
declared" in cmCMakeHostSystemInformationCommand, cmGlobalGenerator and
cmake.cxx (all three now reach later errors).

Both lookups now take the template from std's members
(CxsStdInitListTemplate).

Not fixed by this: cmLocalGenerator.cxx:199 still reports the same message
for a namespace-scope `static auto ruleReplaceVars = { "..." };`; a
stand-alone version of that shape compiles.

Test: cpp17/braced_range_after_an_initializer_list_instance.
