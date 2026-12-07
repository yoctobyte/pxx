---
slug: feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
track: C
prio: 30
type: feature
status: doing
owner: claude-dupwt
created: 2026-12-07
found-by: owner (2026-12-07, "what does it take to compile gcc ... the myth is, it's just macro sugar")
tags: [cppfront, frontend, side-project]
summary: "A contained, dismissable side project (owner 2026-12-07): C++ as its OWN frontend that lowers C++ to C text the way Cfront did, then hands it to the unchanged C frontend. The C frontend stays clean. Phase 1 = C with classes (classes, methods, this, ctors/dtors on scope exit, new/delete, references, single inheritance, virtual functions through a vtable, overloading by mangled name, default arguments, bool/nullptr, C++ casts). Tests are small self-written programs compared with g++. If the lowering model stalls, the project is dropped, not forced into the C frontend."
---

# A Cfront-style C++ frontend, lowered to C

## Owner's framing (2026-12-07)

"the old macro fix. that likely solves a lot. maybe not up-to C++. but at
least some serious effort. and a contained side project, if it doesn't work,
we can dismiss it." Its own frontend, not inside cparser: "keep pxx's C
frontend clean ... add a CPP frontend ... later on, when we get stuck, we can
see." First targets: "anything small. not tied to any source."

## Shape

- `.cpp` / `.cc` / `.cxx` input: the driver preprocesses as for C, then
  `CxxLowerToC` (compiler/cxxfront.inc) rewrites the preprocessed text into C,
  then CLexAll/ParseCProgram run unchanged. `--dump-cpp` shows the lowered C.
- Only the program's own files are lowered (by their `# N "file"` markers);
  system and crtl headers pass through verbatim. Their typedef names and tags
  are harvested so `size_t x;` and `tm t;` are understood.
- Lowering, as Cfront did it:
  - a class is a C struct (`typedef struct C C;`), base fields flattened in
    front, so a `Derived *` is a valid `Base *`;
  - a method is `Ret C__m(C *this, ...)`; a call `o.m(a)` is `C__m(&o, a)`;
  - a virtual method has a slot in `static void *C__vtbl[]`; the class that
    introduces virtuals carries `void **__vptr`; a virtual call goes through
    the slot, the receiver evaluated once in a GNU statement expression;
  - constructors `C__ct`, destructors `C__dt`, run at declaration and at
    every scope exit (block end, return, break, continue);
  - `new`/`delete` are malloc + ctor and dtor + free;
  - references are pointers, dereferenced at each use;
  - an overloaded name gets a signature suffix.

## Not in phase 1 (refused with a message, not miscompiled)

Exceptions, virtual inheritance, lambdas,
the C++ standard library.

## Log

### 2026-12-07 (claude-dupwt): phase 1 lands

compiler/cxxfront.inc (~2,000 lines) and one hook in compiler.pas (`.cpp`,
`.cc`, `.cxx` take the C path; `CxxLowerToC` runs after `CPreprocess`). The C
frontend is unchanged.

test/cpp_classes_basic.cpp, row cpp_basic: classes, init lists, scope
destructors on block end / return / continue, new/delete, a virtual
destructor through a base pointer, a three-level hierarchy with overrides and
a `Base::f()` call, a reference to a base, a reference parameter, overloading
on int vs const char *, default arguments, bool: output equal to g++ 15.2.
Row cpp_refuse_template: a template is refused by name. Namespaces, operator
overloading, exceptions and static members were checked by hand to be refused
the same way.

Next: static members, operator overloading, namespaces, copy constructors
(they gate returning a class with a destructor by value), arrays of objects,
then simple templates.

### 2026-12-07 (claude-dupwt): static members and namespaces

Static data members become globals `C__name` (an in-class initialiser defines
it; otherwise `T C::name = ...;` at file scope does), static member functions
lose `this`; `C::f()`, `C::x`, `obj.x` all reach them. Namespaces are a token
rewrite run before everything else: braces dropped, every name declared at a
namespace's top level spelled `N__name` (nested: `N__M__name`), resolved at
`N::name`, unqualified inside N, under `using namespace N` (block-scoped from
its position onward) and `using N::name`; `::name` is the global. An aggregate
class (no ctor/dtor) takes a C brace initialiser. Row cpp_statns
(test/cpp_static_namespace.cpp): equal to g++ 15.2.

### 2026-12-07 (claude-dupwt): operator overloading

Member and free operators lower to `C__operator_<name>` / `operator_<name>`
(plus, eq, addeq, idx, call, inc, assign, ...); a member operator takes the
left operand as this. The type record now tracks lvalues, so an rvalue
operand is passed as a `(T[1]){e}` copy and an lvalue by address; a
conditional of two lvalues lowers to `*(c ? &a : &b)`. Postfix ++/-- pass the
dummy int. Conversion operators and operator new/delete are refused. Row
cpp_ops (test/cpp_operators.cpp): equal to g++ 15.2.

Found on the way, in the C frontend: returning a struct-valued statement
expression segfaulted (bug-c-returning-a-struct-valued-statement-expression-segfaults,
fixed in ir.inc, row c_retstructse).

### 2026-12-07 (claude-dupwt): copy constructors and value semantics

Modelled on the Itanium C++ ABI. A class is non-trivial when it has a
destructor or a copy constructor (the user's `C(const C &)`, or an implicit
`C__cc` generated when a base or member has one: the bytes, then the base's
and members' own copies over them, then the vptr).
- A non-trivial class passed by value goes as a pointer to a caller-owned
  copy, destroyed at the end of the caller's full expression.
- A call returning one is materialised into a hoisted temporary
  `(*(__cxN = call, &__cxN))`; each full expression (expression statement,
  declarator, condition, for clause, return, constructor init list) declares
  its temporaries in front and destroys them in reverse order after.
- A temporary that initialises an object is elided. `return local;` is NRVO
  (the local is not destroyed), `return temporary;` is elided, any other
  return is a copy.
- Copy-initialisation from a derived object slices: the copy, then the vptr
  of the target class.
- A temporary that would only be built conditionally (inside ?:, && or ||)
  is refused, not miscompiled.
Row cpp_copy (test/cpp_copy_ctor.cpp): a resource-owning string class whose
copies and drops print, plus an implicit member copy and slicing: equal to
g++ 15.2, line for line.

Known deviation: g++ applies NRVO only when every return names the same
local; here each `return local;` returns in place.

### 2026-12-07 (claude-dupwt): arrays of class objects

The type record knows a declared array (`Arr`). A one-dimensional array of
objects -- local or member -- is constructed element by element in order
(from its brace list: copies/elisions or converting constructors; the rest
by the default constructor; `C a[] = {...}` takes its size from the list)
and destroyed in reverse at every scope exit, loops over
`sizeof(a) / sizeof(a[0])`. Member arrays take part in the implicit
constructor, destructor and copy constructor. `new C[n]` constructs each
element; with a destructor it keeps the Itanium count cookie in front, which
`delete[]` reads to destroy in reverse before freeing. Multi-dimensional
object arrays, static ones, nested brace initialisers and an array member in
a constructor's initialiser list are refused by name. Static data members of
a class with a constructor or destructor are now refused too (they were
silently left unconstructed). Row cpp_arrays (test/cpp_object_arrays.cpp):
equal to g++ 15.2.

### 2026-12-07 (claude-dupwt): templates, by substitution

Cfront's way. A token pass after the namespace pass collects every
`template <...>` at file scope -- class templates (type and non-type
parameters, defaults that may name earlier parameters), the out-of-class
definitions of their members, function templates -- and removes them. It then
rewrites each template-id `Name<args>` into one identifier `Name__args` and,
the first time an instance is named, inserts a substituted copy of the class
(the class's own bare name inside it renamed too), then its members, in front
of the item that named it; instances named inside an instance come first.
`X<Y<int>>` splits the `>>`. A function template named with explicit
arguments is instantiated the same way.

Deduced calls are instantiated while lowering, where the argument types are
known: `T`, `T *`, `const T &` take T from the argument less its written
pointers; `X<T>` takes it from an instance of X; trailing defaults fill the
rest. The instance's tokens go at the end of the stream (its body is lowered
there), its prototype is inserted in front of the calling item, and any class
it instantiated is lowered right away in front of the item too (CxLowerNow
saves and restores the state of the function being lowered).

Rows cpp_ctpl (test/cpp_class_templates.cpp) and cpp_ftpl
(test/cpp_function_templates.cpp): equal to g++ 15.2. The refusal row is now
cpp_refuse_exceptions.

Not yet: explicit/partial specialisation (refused), member templates
(refused), template template parameters (refused), dependent names like
`typename T::type`, deduction through anything but the four shapes above.

pxx Pascal gap met on the way (not fixed here): assigning to an element of an
open-array parameter whose elements are dynamic arrays (`args[i] := list` with
`var args: array of TList`) fails with "cannot assign a dynamic array to
record"; FPC accepts it. The template code keeps its arguments in one flat
list instead.

### 2026-12-07 (claude-dupwt): the everyday C++11 bits

Row cpp_modern (test/cpp_modern_basics.cpp), equal to g++ 15.2:

- `using Name = type;` is rewritten to `typedef type Name;` before anything
  else reads "using" (an alias of a function or array type is refused).
- A typedef or alias naming a class of the program is replaced by the class
  name everywhere after it (CxClassAliasPass), so `IntBox(41)` constructs.
- `enum class E : T { A }` lowers to `enum E { E__A }`; `E::A` is `E__A`.
- Types defined inside a class (enum, struct, class, union, typedef) are
  hoisted in front of it as `Outer__Name`, enumerators too; the bare name works
  inside the class and its out-of-class members, `Outer::Name` everywhere.
- Friend declarations are dropped (access is not checked); a friend function
  defined in the class moves after it as a free function.
- `auto` locals with an `=` initialiser: the initialiser is parsed once with
  its output discarded to get the type (references and top-level const
  dropped; `auto *`, `auto &`, `const auto &` work).
- Range-based for over arrays: by value, `auto &`, `const auto &`. Over a
  class (begin/end), a temporary, or copying a non-trivial class: refused.
- Default member initialisers: applied by every constructor for members its
  initialiser list does not name; a class with one gets an implicit
  constructor. They were silently DROPPED before -- a miscompile, not a
  refusal. (Order: list members first, then these; differs from C++ only
  when an initialiser reads a later member.)
- Binary arithmetic now follows the usual conversions (`int / double` is
  double); it kept the left type before, which `auto` exposed.
- An anonymous `enum { ... };` at file scope failed to parse; now passed to C.

### 2026-12-07 (claude-dupwt): range-based for over containers

A class whose begin() and end() (its own or a base's) return plain pointers
is iterated by pointer from begin() to end(). Iterator classes with
operator++/!=/* and virtual begin/end are still refused. Row cpp_rangefor
(test/cpp_range_for_containers.cpp), equal to g++.

### 2026-12-07 (claude-dupwt): conversion operators

`operator T() const` is renamed on tokens into the method
`T operator_conv__T()` (out of class, the type moves before `C::`). An
object meeting a scalar is converted by it: an operator with no overload,
an if/while/switch condition, `!`, C and static_cast casts, initialisers,
assignments, arguments (ranked below every standard conversion in overload
resolution), returns. The one returning the wanted type wins, else the
first. Found through bases and references. Not yet: a for condition,
conversion to a class type (that is a constructor's job), `explicit`
is not enforced. Row cpp_convop (test/cpp_conversion_operators.cpp),
equal to g++.

### 2026-12-07 (claude-dupwt): multiple inheritance

Non-virtual, as Cfront 2.0 had it. The first base stays flattened in front;
every further base B is an embedded member `__b_B`, so construction,
destruction, copying and layout reuse the member machinery (the init list
may name B). Fields and methods of B are reached by appending the member
path, from outside and through implicit this. Upcasts to B: a pointer takes
the member's address (null stays null), an object or reference appends the
path -- in arguments (ranked as a base conversion), initialisers,
reference bindings and assignments. Virtuals of B keep working through B's
own vptr. Refused: overriding a virtual of a further base (needs a
this-adjusting thunk), virtual inheritance. Row cpp_multi
(test/cpp_multiple_inheritance.cpp), equal to g++.

### 2026-12-07 (claude-dupwt): where the lowering stands, and where it stops

Everything Cfront itself lowered to C is now lowered, each feature with a
row equal to g++ 15.2:

| Cfront | feature | row |
|---|---|---|
| 1.x | classes, members, ctors/dtors, new/delete, overloading, references, defaults | cpp_basic |
| 1.x | static members, namespaces (later C++, same mechanism) | cpp_statns |
| 2.0 | operator overloading | cpp_ops |
| 2.0 | copy constructors, value semantics, temporaries, NRVO | cpp_copy |
| 2.0 | arrays of objects, new[]/delete[] | cpp_arrays |
| 2.0 | conversion operators | cpp_convop |
| 2.0 | multiple inheritance (non-virtual) | cpp_multi |
| 3.0 | class templates | cpp_ctpl |
| 3.0 | function templates, deduced and explicit | cpp_ftpl |
| C++11 | aliases, scoped enums, nested types, friends, auto, range for, member initialisers | cpp_modern, cpp_rangefor |

Where a source-to-C rewrite runs out -- refused by name, never miscompiled:

- Exceptions. This is where Cfront stopped too (Cfront 4.0 was abandoned
  over them). Lowerable in principle with setjmp/longjmp plus a registry of
  live objects per frame, but every call becomes a possible exit and every
  object needs unwind bookkeeping; not a rewrite, a runtime.
- Overriding a virtual of a further base, and virtual inheritance: need
  this-adjusting thunks and virtual-base offsets in the vtable. Mechanical
  but a vtable redesign.
- Lambdas: a capturing lambda is a struct plus a function (lowerable);
  not started.
- The standard library: a library, not a language feature; out of scope.
- Template specialisation, member templates, dependent names
  (`typename T::x`): extend the token-level instantiation.

### 2026-12-07 (claude-dupwt): the macro side -- lib/crtl/include/cxxmacros.h

The same idioms for plain C, by hand, with macros: classes and single
inheritance (base first), vtables and virtual calls, a virtual
destructor, new/delete, scope-bound destruction (CX_SCOPED, on
__attribute__((cleanup)) -- which pxx ignored until
bug-c-the-cleanup-attribute-was-ignored), a vector "template" by token
pasting, generic max/min/swap on __typeof__, overloading on _Generic,
exceptions on setjmp/longjmp with rethrow, namespaces. The header lists
where macros stop: nothing implicit (this, ctor/dtor calls, upcasts to a
further base), no operators or access control, a throw runs no
destructors, templates are instantiated by hand. Row c_cxxmacros
(test/c_cxx_macros.c), equal to gcc.
