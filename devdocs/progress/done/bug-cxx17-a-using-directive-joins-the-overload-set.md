---
title: "C++17: functions nominated by a using-directive did not join an unqualified call's overload set"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. Unqualified lookup stopped at the first scope declaring the name and built the overload set from that declaration's chain alone. With `using namespace std;` at file scope, `remove (b, e, v)` found only stdio's ::remove (const char *): no viable function (ninja's manifest_parser.cc). CxsName now adds, for an unqualified function name, the same-named functions of every namespace nominated by a using-directive in the scopes from the use out to the scope where lookup found the name (CxsWithUsingOverloads). Names nominated further out stay hidden by a closer declaration, as [namespace.udir]/2 has it. Test test/cpp17/using_directive_joins_the_overload_set.cpp."
---
