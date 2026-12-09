---
slug: bug-cpp17-explicit-template-arguments-still-deduced-from-the-call
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: twice<short>(5) with template<class T> T twice(T) was 'no viable function' (frank-user): the argument was still deduced from and int conflicted with the explicit short. CxtDeduce now skips a function parameter whose template parameters the explicit arguments all give ([temp.arg.explicit]/6), and the argument converts. Row cxx_template covers it."
status: done
---

# Explicit template arguments were still deduced from the call

    template <class T> T twice(T x) { return x + x; }
    int main() { return twice<short>(5); }

gave "no viable function for a call to `twice`". With T given explicitly, the parameter `T` takes part in no deduction, so the argument converts implicitly, int to short ([temp.arg.explicit]/6). `CxtDeduce` deduced from it anyway, and `int` conflicted with the explicit `short`.

## Fix

`CxtMentionsUnfixed(pt, nExplicit)` checks whether a parameter type mentions a template parameter the explicit arguments did not give. A pack, or a shape it does not know, counts as mentioning one. When none is mentioned, deduction skips that parameter, and overload resolution converts the argument to the specialization's parameter type.

## Test

Row `cxx_template`: `twice<short>(5)` gives `_Z5twiceIsET_S0_`, as g++ does.
