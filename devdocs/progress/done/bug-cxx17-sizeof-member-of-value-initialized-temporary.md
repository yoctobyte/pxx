# bug: `sizeof (T ().m)` was parsed as sizeof of a type-id

cmake cmELF.cxx:

    static_assert(sizeof(ELF_Dyn().d_un.d_val) == sizeof(ELF_Dyn().d_un.d_ptr), "...");

`ELF_Dyn ()` is a valid type-id (a function returning ELF_Dyn), so the
sizeof parser took it and then expected `)`: "expected `)` (at `.`)". A
type-id is chosen only when it can be one ([dcl.ambig.res]), and a type-id
followed by `.` cannot. When the type-id is not followed by `)`, the parser
now goes back and parses the operand as an expression.

Test: cpp17/sizeof_of_a_member_of_a_value_initialized_temporary.
