---
slug: bug-cpp17-nested-classes-of-class-template-instances
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: a class nested in a class template (basic_ostream<C,T>::sentry) was shared by every instance. Inside O<char>'s members `sentry` meant the pattern's class, referenced as _ZN1O6sentryC1Ei (undefined; g++ _ZN1OIcE6sentryC1Ei), or had no viable constructor when its parameters were dependent (frank-user). CxtInstantiateClass now clones nested classes into the instance (CxtCloneMembers, recursive), and CxtSubstType maps the pattern's nested class to the instance's (CxtNestedInstance). Row cxx_template covers it."
status: done
---

# Nested classes of class template instances

frank-user's repro (libstdc++ needs it for `basic_ostream<C,T>::sentry`):

    template <class C> struct O {
      class sentry { public: explicit sentry(int) {} };
      int put(C c) { sentry s(1); return 0; }
    };
    int main() { O<char> o; return o.put(65); }

This referenced the undefined `_ZN1O6sentryC1Ei`; g++ emits `_ZN1OIcE6sentryC1Ei`. With `sentry(C)` the call had no viable function, because the pattern constructor's parameter was dependent.

`CxtInstantiateClass` copied each member decl but let it share the pattern's inner scope. A nested class therefore had one set of members for all instances, and `CtTyClass(pattern sentry)` in a member body was never substituted, since a class type is not dependent.

## Fix

- `CxtCloneMembers(src, dst)`, split out of `CxtInstantiateClass`, gives a nested class or union its own scope, owned by the clone. Its bases are substituted and its members are cloned the same way, recursively. Other members still share the pattern's inner scope until their bodies are instantiated.
- `CxtNestedInstance(d)` maps a class nested in a pattern to the same-named class in the instance that the current context's bound arguments give. It recurses through enclosing nested classes. `CxtSubstType` uses it for class types, so a local `sentry s(1);` in `O<char>::put` has type `O<char>::sentry`.

Member functions of the clone are instantiated on use as before. `CxtPushEnclosing` walks up from the clone's scope to `O<char>`, which supplies the arguments.

Nested enums are still shared with the pattern.

## Test

Row `cxx_template`: `Ox<C>` with `struct sentry { static int id(C); }`. `Ox<char>::sentry::id` gives `_ZN2OxIcE6sentry2idEc`, as g++ does. Under `C = char`, the pattern's `sentry` substitutes to `Ox<char>`'s own.
