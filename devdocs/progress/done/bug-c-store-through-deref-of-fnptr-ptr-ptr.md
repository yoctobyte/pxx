# bug: `(*pp) = f` with pp a pointer to a pointer to a function pointer

`int (***acc (void *))(...)` (or a variable `int (***p)(...)`) kept the
returned function pointer's call signature, as if it were directly
callable. Unary `*` treats an operand with a call signature as a function
pointer, whose dereference is a no-op, so `(*acc (&d)) = f;` assigned to
the call itself: `IR_UNSUPPORTED: frontend could not lower AST node
(kind 8)`. libstdc++'s std::function manager for a function-pointer target
lowers to exactly that (`_Any_data::_M_access<F *>`); cmake's cpack.cxx.

The `(**name)` case already moved the signature to the pointee; three or
more stars now carry no signature at this level, pointer depth stars - 1.
A call through three levels (`(**acc (d))(x)`) is now refused ("a call
through an expression whose function type pxx cannot determine"); before it
called the triple pointer itself.

Test: test/c_store_through_deref_of_fnptr_ptr_ptr.c (rc 42, gcc too).
