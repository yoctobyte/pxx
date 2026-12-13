# bug: `friend class Array;` beside an enumerator Array declared a second class

llvm json::Value has `enum Kind { Null, Boolean, Number, String, Array,
Object }` and, later, `friend class Array; friend class Object;`. The
friend path looked the name up with ordinary lookup, found the enumerator,
and declared a new class json::Array, which hid the real one: every later
out-of-line `Array::insert (const_iterator P, ...)` said "expected `)`"
(JSON.h:566, 8 LLVMSupport units). An elaborated type specifier skips
non-type names ([basic.lookup.elab]); the friend path now falls back to
CpLookupTag when it finds an enumerator.

Next error in those units: AlignOf.h:26 `std::max({...})`, ticketed as
backlog-cfront/bug-cxx17-deduce-initializer-list-param-from-braced-list.md.

Test: cpp17/friend_class_skips_an_enumerator_of_that_name.
