# bug: `new (Alloc (x)) T (...)` misparsed, and user placement operator new never called

llvm MemoryBuffer.cpp: `new (NamedBufferAlloc (BufferName))
MemoryBufferMem<MemoryBuffer> (...)` with a global
`void *operator new (size_t, const NamedBufferAlloc &)` that allocates
room for the buffer name after the object.

1. The parser took `(NamedBufferAlloc (BufferName))` for `new (type-id)`
   because it starts with a type ("expected `;`" / "expected a parameter
   type"). A parenthesis followed by a type is now the placement form.
2. Placement arguments other than one pointer were dropped: the emitter
   always called _Znwm. CxsNew now resolves `operator new (sizeof (T),
   args...)` as an ordinary call when the first placement argument is a
   class object other than std::nothrow_t, and the emitter allocates
   through it. The (void *) form and nothrow keep their old lowering.
   A class-scope T::operator new is still not looked up.

Test: cpp17/placement_new_with_a_class_object_argument.
