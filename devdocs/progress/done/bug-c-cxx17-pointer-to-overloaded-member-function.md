---
title: "C++17: &C::f of an overloaded member function, picked by the target type"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: &C::f of an overloaded member function, picked by the target type

gcc sym-exec-state.cc:1308 `add_binary_cond (arg1, arg2, &state::add_equal_cond)`:
add_equal_cond is overloaded (a member taking two value pointers and one taking two
trees), and the parameter is `void (state::*)(value *, value *)`. CxsUnary refused
it: "a pointer to an overloaded member function is not supported yet".

Fix: `&C::f` of an overload set stays untyped with the set on the node.
CxoFuncTarget and CxsIsFuncTarget accept a member-function pointer target, the
overload ICS check accepts the `&` node, and CxsAddrOfOverload picks among the
non-static members when the target is a member pointer. CxsConvert then types the
node as that member's pointer. This covers parameters, initialization and
assignment.

Test: cpp17/pointer_to_overloaded_member (fails on the old compiler).
