---
title: "C++17: T x ({...}) with a constructor taking the list itself was built as a T from the elements"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxsCtorCall took a single braced argument as making a T for the implicit move constructor whenever the class declares no copy, move or initializer_list constructor (gcc's scalar_cond_masked_key pred_cond ({ cond, 1 })). When a user constructor takes the list directly (G (const std::vector<std::string> &) with G g ({\"C\", \"CXX\", \"NONE\"}); reported by pxx2 from llvm), building a G from three elements found no viable constructor. The branch now runs only when overload resolution over the user constructors fails for the list. Unblocks llvm UnicodeNameToCodepoint.cpp:413 (std::optional from a braced list). Test test/cpp17/braced_argument_to_a_single_constructor_parameter_builds_the_parameter.cpp."
---
