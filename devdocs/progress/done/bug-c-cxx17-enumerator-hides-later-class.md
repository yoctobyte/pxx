---
title: "C++17: a class name hid an enumerator of the same name declared before it"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `loop` the enumerator vs `class loop`

gcc config/i386/i386-options.cc and i386-expand.cc failed with "`loop` is
not a value" at x86-tune-costs.h:1171 (`{6, loop, false}`). The enumerator
comes from stringop.def (enum stringop_alg). cfgloop.h then declares
`class loop` in the same scope. In C++ the class name is hidden by the
enumerator whichever comes first ([basic.scope.hiding]/2). The parser
already knew that (CpTagHidden), but CxsName took the latest declaration,
the class.

Fix: CxsName, given a class, union or enum, walks CtDShadow for a variable,
function, enumerator or field of the same name in the same scope and uses it.

Test: cpp17/enumerator_hides_later_class.
