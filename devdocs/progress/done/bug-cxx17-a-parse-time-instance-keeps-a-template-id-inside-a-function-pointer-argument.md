# C++: a parse-time instance keeps a template-id inside a function-pointer argument

Found 2026-12-27 in the llvm census (rest of lib/): lib/ExecutionEngine/Interpreter/ExternalFunctions.cpp:279,
"no viable function for a call to `_Rb_tree_iterator`".

## Model

```cpp
template <typename T> struct AR { int n; };
struct GV { int v; };
typedef GV (*ExFunc)(AR<GV>);
template <typename A, typename B> struct P { A a; B b; };
template <typename T> struct Al { };
template <typename T, typename A> struct Tree {
  struct It { It() {} explicit It(int *) {} };
  typedef It iterator;
  iterator find() { return iterator(nullptr); }
};
template <typename K, typename V, typename A = Al<P<const K, V>>> struct M {
  typedef Tree<P<const K, V>, A> Rep;
  Rep t;
  typedef typename Rep::iterator iterator;
  iterator find() { return t.find(); }
};
int main() { M<int, ExFunc> m; M<int, ExFunc>::iterator i = m.find(); (void)i; return 0; }
```

g++ accepts it. pxx: "no viable function for a call to `It`". (A copy of the model is
in ~/.claude/projects/-home-neo-pxx/scripts/wip/parse-time-instance-with-template-id-in-funcptr-arg.cpp.)

## What is known

- Only the defaulted third argument triggers it: `M<int, ExFunc, Al<P<const int, ExFunc>>>` works,
  and so does `decltype (m)::iterator`.
- `M<int, ExFunc>::iterator` is resolved while parsing: CpParseQualifier calls CpSpecScopeHook
  (CxtSpecScope), which instantiates M<int, ExFunc> from the arguments as written. Inside ExFunc,
  AR<GV> is still a template-id (ctkSpecial), so the default
  Al<P<const int, GV (*) (AR<GV>)>> and the Tree<...> it names are instances keyed by that
  template-id.
- Sema later resolves `m`'s type with AR<GV> as the class instance, which gives another Tree<...>
  and another It. The two iterator types differ.
- Making CxsResolvableArg look into template-id arguments of template-id arguments did not help:
  the written type never reaches CxsResolveT's ctkDependent arm. It is a class from the parser on.

## Ways out (not tried)

1. Key class instances structurally, so that a concrete template-id and the instance it names give
   the same key (CxtArgsKeyS over a canonical type walk). Wide effect: every instance key.
2. In CxtSpecScope, turn concrete template-ids inside the arguments (through pointers, references
   and function types) into their instances before instantiating. The risk is instantiating at
   parse time too early (see CpSameRedeclType's note on gcc's splay-tree-utils).
3. In sema, map a class whose instance arguments still hold resolvable template-ids to the instance
   of its resolved arguments (outer and nested classes).

## Fixed 2026-12-27

Way out 2, narrowed: CxtSpecScope makes the instances of concrete class template-ids found inside a
function type in an argument (CxtFnArgConcrete), before instantiating at parse time. Elsewhere in an
argument a template-id stays. Test: test/cpp17/a_qualified_member_type_written_with_a_function_pointer_argument_names_the_same_instance.cpp.
