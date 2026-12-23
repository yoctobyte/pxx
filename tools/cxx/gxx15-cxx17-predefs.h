/* g++ 15 -std=c++17 predefined C++ feature-test and identity macros
   (`g++ -std=c++17 -dM -E -x c++ /dev/null`, the __cpp_/__GXX/__GNUG__/
   __STDCPP lines). With -fno-exceptions -fno-rtti, __cpp_exceptions,
   __cpp_rtti and __GXX_RTTI are absent: pxx predefines __PXX_NO_RTTI__ and
   __PXX_NO_EXCEPTIONS__ for those flags, and this file tests them. Generated 2026-12-08 for the
   C++17 frontend; see feature-cpp17-libstdcxx-15-header-census. */
#define __cpp_aggregate_bases 201603L
#define __cpp_aggregate_nsdmi 201304L
#define __cpp_alias_templates 200704L
#define __cpp_aligned_new 201606L
#define __cpp_attributes 200809L
#define __cpp_binary_literals 201304L
#define __cpp_capture_star_this 201603L
#define __cpp_constexpr 201603L
#define __cpp_decltype 200707L
#define __cpp_decltype_auto 201304L
#define __cpp_deduction_guides 201703L
#define __cpp_delegating_constructors 200604L
#define __cpp_digit_separators 201309L
#define __cpp_enumerator_attributes 201411L
#ifndef __PXX_NO_EXCEPTIONS__
#define __cpp_exceptions 199711L
#endif
/* g++'s GNU spelling of the same, outside the __cpp_ set this file was cut
   from: fmt (core.h) and others test `defined(__GNUC__) &&
   !defined(__EXCEPTIONS)` and without it built with exceptions off
   (an assert where fmt::format_error should be thrown). libstdc++ itself
   does not test it */
#ifndef __PXX_NO_EXCEPTIONS__
#define __EXCEPTIONS 1
#endif
#define __cpp_fold_expressions 201603L
#define __cpp_generic_lambdas 201304L
#define __cpp_guaranteed_copy_elision 201606L
#define __cpp_hex_float 201603L
#define __cpp_if_constexpr 201606L
#define __cpp_inheriting_constructors 201511L
#define __cpp_init_captures 201304L
#define __cpp_initializer_lists 200806L
#define __cpp_inline_variables 201606L
#define __cpp_lambdas 200907L
#define __cpp_namespace_attributes 201411L
#define __cpp_nested_namespace_definitions 201411L
#define __cpp_noexcept_function_type 201510L
#define __cpp_nontype_template_args 201411L
#define __cpp_nontype_template_parameter_auto 201606L
#define __cpp_nsdmi 200809L
#define __cpp_range_based_for 201603L
#define __cpp_raw_strings 200710L
#define __cpp_ref_qualifiers 200710L
#define __cpp_return_type_deduction 201304L
#ifndef __PXX_NO_RTTI__
#define __cpp_rtti 199711L
#endif
#define __cpp_runtime_arrays 198712L
#define __cpp_rvalue_reference 200610L
#define __cpp_rvalue_references 200610L
#define __cpp_sized_deallocation 201309L
#define __cpp_static_assert 201411L
#define __cpp_structured_bindings 201606L
#define __cpp_template_auto 201606L
#define __cpp_template_template_args 201611L
#define __cpp_threadsafe_static_init 200806L
#define __cpp_unicode_characters 201411L
#define __cpp_unicode_literals 200710L
#define __cpp_user_defined_literals 200809L
#define __cpp_variable_templates 201304L
#define __cpp_variadic_templates 200704L
#define __cpp_variadic_using 201611L
#define __GNUG__ 15
#define __GXX_ABI_VERSION 1020
/* empty, as g++ has it: glibc's __REDIRECT (__ASMNAME) stringizes it in
   front of the asm label, so undefined it named __USER_LABEL_PREFIX____isoc23_strtoul */
#define __USER_LABEL_PREFIX__
#define __GXX_CONSTEXPR_ASM__ 1
#define __GXX_EXPERIMENTAL_CXX0X__ 1
#ifndef __PXX_NO_RTTI__
#define __GXX_RTTI 1
#endif
#define __GXX_WEAK__ 1
#define __STDCPP_DEFAULT_NEW_ALIGNMENT__ 16
#define __STDCPP_THREADS__ 1

/* the float, double and long double limits (the __FLT_/__DBL_/__LDBL_ lines
   of the same dump): <ext/numeric_traits.h> reads __FLT_DIG__ & co */
#define __DBL_DECIMAL_DIG__ 17
#define __DBL_DENORM_MIN__ double(4.94065645841246544176568792868221372e-324L)
#define __DBL_DIG__ 15
#define __DBL_EPSILON__ double(2.22044604925031308084726333618164062e-16L)
#define __DBL_HAS_DENORM__ 1
#define __DBL_HAS_INFINITY__ 1
#define __DBL_HAS_QUIET_NAN__ 1
#define __DBL_IS_IEC_60559__ 1
#define __DBL_MANT_DIG__ 53
#define __DBL_MAX_10_EXP__ 308
#define __DBL_MAX__ double(1.79769313486231570814527423731704357e+308L)
#define __DBL_MAX_EXP__ 1024
#define __DBL_MIN_10_EXP__ (-307)
#define __DBL_MIN__ double(2.22507385850720138309023271733240406e-308L)
#define __DBL_MIN_EXP__ (-1021)
#define __DBL_NORM_MAX__ double(1.79769313486231570814527423731704357e+308L)
#define __FLT_DECIMAL_DIG__ 9
#define __FLT_DENORM_MIN__ 1.40129846432481707092372958328991613e-45F
#define __FLT_DIG__ 6
#define __FLT_EPSILON__ 1.19209289550781250000000000000000000e-7F
#define __FLT_HAS_DENORM__ 1
#define __FLT_HAS_INFINITY__ 1
#define __FLT_HAS_QUIET_NAN__ 1
#define __FLT_IS_IEC_60559__ 1
#define __FLT_MANT_DIG__ 24
#define __FLT_MAX_10_EXP__ 38
#define __FLT_MAX__ 3.40282346638528859811704183484516925e+38F
#define __FLT_MAX_EXP__ 128
#define __FLT_MIN_10_EXP__ (-37)
#define __FLT_MIN__ 1.17549435082228750796873653722224568e-38F
#define __FLT_MIN_EXP__ (-125)
#define __FLT_NORM_MAX__ 3.40282346638528859811704183484516925e+38F
#define __FLT_RADIX__ 2
#define __LDBL_DECIMAL_DIG__ 21
#define __LDBL_DENORM_MIN__ 3.64519953188247460252840593361941982e-4951L
#define __LDBL_DIG__ 18
#define __LDBL_EPSILON__ 1.08420217248550443400745280086994171e-19L
#define __LDBL_HAS_DENORM__ 1
#define __LDBL_HAS_INFINITY__ 1
#define __LDBL_HAS_QUIET_NAN__ 1
#define __LDBL_IS_IEC_60559__ 1
#define __LDBL_MANT_DIG__ 64
#define __LDBL_MAX_10_EXP__ 4932
#define __LDBL_MAX__ 1.18973149535723176502126385303097021e+4932L
#define __LDBL_MAX_EXP__ 16384
#define __LDBL_MIN_10_EXP__ (-4931)
#define __LDBL_MIN__ 3.36210314311209350626267781732175260e-4932L
#define __LDBL_MIN_EXP__ (-16381)
#define __LDBL_NORM_MAX__ 1.18973149535723176502126385303097021e+4932L
/* g++ predefines _GNU_SOURCE in C++ mode (libstdc++ needs glibc's GNU
   declarations): without it std::condition_variable::wait_until on
   steady_clock met an undeclared pthread_cond_clockwait (bits/std_mutex.h).
   Guarded: build systems often pass -D_GNU_SOURCE=1 as well. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
/* g++ 15.2's version. The preprocessor's own __GNUC__ 2.7 (cpreproc.inc,
   chosen for C) held in C++ too, so code saw a gcc older than 5: fmt's
   bundled googletest took `std::has_trivial_copy_constructor<T>` (gone
   from libstdc++), and gcc's own sources had GCC_VERSION 2007 where g++
   sees 15002, a different insn_data_d layout */
#undef __GNUC__
#define __GNUC__ 15
#undef __GNUC_MINOR__
#define __GNUC_MINOR__ 2
#undef __GNUC_PATCHLEVEL__
#define __GNUC_PATCHLEVEL__ 0
