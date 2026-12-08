// __has_builtin in C++ mode for gcc's type-trait builtins: pxx answers as g++ 15
// does -- yes for each trait the C++17 frontend evaluates, no for names g++
// does not have. The row compares `pascal26 --dump-cpp` with `g++ -E`.
#if __has_builtin(__has_virtual_destructor)
YES __has_virtual_destructor
#else
NO __has_virtual_destructor
#endif
#if __has_builtin(__is_abstract)
YES __is_abstract
#else
NO __is_abstract
#endif
#if __has_builtin(__is_aggregate)
YES __is_aggregate
#else
NO __is_aggregate
#endif
#if __has_builtin(__is_array)
YES __is_array
#else
NO __is_array
#endif
#if __has_builtin(__is_assignable)
YES __is_assignable
#else
NO __is_assignable
#endif
#if __has_builtin(__is_base_of)
YES __is_base_of
#else
NO __is_base_of
#endif
#if __has_builtin(__is_bounded_array)
YES __is_bounded_array
#else
NO __is_bounded_array
#endif
#if __has_builtin(__is_class)
YES __is_class
#else
NO __is_class
#endif
#if __has_builtin(__is_const)
YES __is_const
#else
NO __is_const
#endif
#if __has_builtin(__is_constructible)
YES __is_constructible
#else
NO __is_constructible
#endif
#if __has_builtin(__is_convertible)
YES __is_convertible
#else
NO __is_convertible
#endif
#if __has_builtin(__is_convertible_to)
YES __is_convertible_to
#else
NO __is_convertible_to
#endif
#if __has_builtin(__is_empty)
YES __is_empty
#else
NO __is_empty
#endif
#if __has_builtin(__is_enum)
YES __is_enum
#else
NO __is_enum
#endif
#if __has_builtin(__is_final)
YES __is_final
#else
NO __is_final
#endif
#if __has_builtin(__is_function)
YES __is_function
#else
NO __is_function
#endif
#if __has_builtin(__is_member_function_pointer)
YES __is_member_function_pointer
#else
NO __is_member_function_pointer
#endif
#if __has_builtin(__is_member_object_pointer)
YES __is_member_object_pointer
#else
NO __is_member_object_pointer
#endif
#if __has_builtin(__is_member_pointer)
YES __is_member_pointer
#else
NO __is_member_pointer
#endif
#if __has_builtin(__is_nothrow_assignable)
YES __is_nothrow_assignable
#else
NO __is_nothrow_assignable
#endif
#if __has_builtin(__is_nothrow_constructible)
YES __is_nothrow_constructible
#else
NO __is_nothrow_constructible
#endif
#if __has_builtin(__is_object)
YES __is_object
#else
NO __is_object
#endif
#if __has_builtin(__is_pod)
YES __is_pod
#else
NO __is_pod
#endif
#if __has_builtin(__is_pointer)
YES __is_pointer
#else
NO __is_pointer
#endif
#if __has_builtin(__is_polymorphic)
YES __is_polymorphic
#else
NO __is_polymorphic
#endif
#if __has_builtin(__is_reference)
YES __is_reference
#else
NO __is_reference
#endif
#if __has_builtin(__is_same)
YES __is_same
#else
NO __is_same
#endif
#if __has_builtin(__is_same_as)
YES __is_same_as
#else
NO __is_same_as
#endif
#if __has_builtin(__is_scoped_enum)
YES __is_scoped_enum
#else
NO __is_scoped_enum
#endif
#if __has_builtin(__is_standard_layout)
YES __is_standard_layout
#else
NO __is_standard_layout
#endif
#if __has_builtin(__is_trivial)
YES __is_trivial
#else
NO __is_trivial
#endif
#if __has_builtin(__is_trivially_assignable)
YES __is_trivially_assignable
#else
NO __is_trivially_assignable
#endif
#if __has_builtin(__is_trivially_constructible)
YES __is_trivially_constructible
#else
NO __is_trivially_constructible
#endif
#if __has_builtin(__is_trivially_copyable)
YES __is_trivially_copyable
#else
NO __is_trivially_copyable
#endif
#if __has_builtin(__is_unbounded_array)
YES __is_unbounded_array
#else
NO __is_unbounded_array
#endif
#if __has_builtin(__is_union)
YES __is_union
#else
NO __is_union
#endif
#if __has_builtin(__is_volatile)
YES __is_volatile
#else
NO __is_volatile
#endif
#if __has_builtin(__underlying_type)
YES __underlying_type
#else
NO __underlying_type
#endif
#if __has_builtin(__remove_cv)
YES __remove_cv
#else
NO __remove_cv
#endif
#if __has_builtin(__remove_const)
YES __remove_const
#else
NO __remove_const
#endif
#if __has_builtin(__remove_volatile)
YES __remove_volatile
#else
NO __remove_volatile
#endif
#if __has_builtin(__remove_cvref)
YES __remove_cvref
#else
NO __remove_cvref
#endif
#if __has_builtin(__remove_reference)
YES __remove_reference
#else
NO __remove_reference
#endif
#if __has_builtin(__remove_pointer)
YES __remove_pointer
#else
NO __remove_pointer
#endif
#if __has_builtin(__remove_extent)
YES __remove_extent
#else
NO __remove_extent
#endif
#if __has_builtin(__remove_all_extents)
YES __remove_all_extents
#else
NO __remove_all_extents
#endif
#if __has_builtin(__add_const)
YES __add_const
#else
NO __add_const
#endif
#if __has_builtin(__add_volatile)
YES __add_volatile
#else
NO __add_volatile
#endif
#if __has_builtin(__add_cv)
YES __add_cv
#else
NO __add_cv
#endif
#if __has_builtin(__decay)
YES __decay
#else
NO __decay
#endif
#if __has_builtin(__builtin_expect)
YES __builtin_expect
#else
NO __builtin_expect
#endif
#if __has_builtin(__is_nonsense)
YES __is_nonsense
#else
NO __is_nonsense
#endif
#if __has_builtin(__add_pointer)
YES __add_pointer
#else
NO __add_pointer
#endif
#if __has_builtin(__add_lvalue_reference)
YES __add_lvalue_reference
#else
NO __add_lvalue_reference
#endif
#if __has_builtin(__add_rvalue_reference)
YES __add_rvalue_reference
#else
NO __add_rvalue_reference
#endif
