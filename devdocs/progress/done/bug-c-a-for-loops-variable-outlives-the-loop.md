---
summary: "C: after `for (int n = 0; n < 3; n++) ...` an outer n still read the loop's n"
type: bug
prio: 85
track: C
status: done
---
# A for loop's variable outlives the loop

ParseCBlockAST unhooks a block's locals at the brace; ParseCForAST did not for its declaration. Any
later use of an outer variable or parameter of that name, in the same block, got the loop's value.
Silent, in every release. C++ was right (it lowers its own scopes).

The unhooking is CUnhookSyms now, used by blocks, statement expressions and for.
A struct tag or an enumerator declared there ends with the loop too.
Tests: `c_names_and_tags_by_scope`, `c_a_for_loops_variable_ends_with_the_loop`.
