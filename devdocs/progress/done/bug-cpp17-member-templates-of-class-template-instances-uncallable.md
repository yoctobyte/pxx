---
slug: bug-cpp17-member-templates-of-class-template-instances-uncallable
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: a member template of a class template instance (Os<char>::ins<V>, libstdc++'s basic_ostream::_M_insert) could not be called. Sema's CxsIsFuncLike took it for a non-function ('`ins` is a template, not a value'), and deduction and mangling read the member template's own type, not its function's. The clone now carries the function's type under the instance's arguments, which deduction (CxtFuncPatternType) and the bridge use. o.ins(7L) and an unqualified ins(...) inside put run as g++; Om<char>::put<int> mangles _ZN2OmIcE3putIiEEiT_c. Row cxx_template covers it."
status: done
---

# Member templates of class template instances could not be called

    template <class C> struct Os {
      template <class V> Os &ins(V v);
      Os &put(int n) { return ins(static_cast<long>(n)); }
    };

`o.ins(7L)` and `put`'s call both failed. This is `std::cout << 42`'s path: `basic_ostream<char>::operator<<(int)` calls `_M_insert(static_cast<long>(__n))`.

An instance's member template is a clone whose `CtDPattern` is the class template's member template (itself a template), not the function. Three readers assumed one step:
- `CxsIsFuncLike` (cxx_sema; frank-user agreed to the change) said "is a template, not a value";
- `CxtDeduce` read the template's type, which is no function type, so nothing was viable;
- `CxbSymbol` mangled `void()`.

## Fix

- `CxtCloneMembers` gives a member template's clone its function's type, with the instance's arguments substituted and its own parameters left in place.
- `CxtFuncPatternType` returns that type to deduction, `[temp.deduct.funcaddr]` and the substitution check.
- The bridge mangles a specialization of the clone from it.
- `CxsIsFuncLike` follows the pattern one step further.

## Test

Row `cxx_template`: `template <class C> struct Om { template <class V> int put(V, C); }`. `om.put(5, 'c')` deduces V = int and gives `_ZN2OmIcE3putIiEEiT_c`, as g++ does (36 symbols as g++). End to end, `o.ins(7L); o.put(42);` prints 7 and 42.

`std::cout << 42` now gets as far as `_M_insert<long>`. Its definition is the out-of-class `template<...> template<typename _ValueT> basic_ostream<...>::_M_insert` in ostream.tcc, which is not yet found ("has no definition to instantiate"). That is next.
