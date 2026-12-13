# bug: `static auto v = { ... };` was a bare auto in a function analysed before it

cmake cmLocalGenerator.cxx:

    static auto ruleReplaceVars = { "CMAKE_${LANG}_COMPILER", ... };   // line 74
    cmLocalGenerator::cmLocalGenerator(...) {                          // declared in the header
      ...
      for (std::string replaceVar : ruleReplaceVars) { ... }           // line 199: "`begin` was not declared"

CxsAnalyze queues roots by declaration index. The constructor was
declared in cmLocalGenerator.h, so its body (defined in the .cxx) was
analysed before the variable's initializer. CxsDeduceAutoOnUse deduces such
a variable on first use, but skipped a braced-list initializer, so the
range-for saw the bare `auto` (no class, no member begin) and fell back to
ADL begin(range). A braced-list initializer now runs the variable's whole
initialization (CxsVarInit, which makes the std::initializer_list) on use;
CxsVarInit runs once per variable (CxsVarInitDone).

Found by reducing the unit: a free function declared after the variable
compiles, and the trigger is only the declaration order.

Test: cpp17/auto_braced_list_global_used_by_a_function_declared_earlier.
