# bug: `string_view == derived-of-string_view` is ambiguous

Status: done

cmake's census: 19 units "ambiguous for `operator==`" (string_view:665/672,
stl_function.h:378 through std::equal_to, cmValue.cxx's
`value == "NOTFOUND"_s` with cm::static_string_view : string_view).

libstdc++ declares operator==(sv, sv), (sv, __type_identity_t<sv>) and
(__type_identity_t<sv>, sv). With a derived class on one side all three are
viable with the same conversions, and partial ordering picks (sv, sv): the
others have a non-deduced context. CxtAtLeastAsSpecialized substituted the
synthesized arguments into __type_identity_t<sv<S0, S1>>, which resolved to
sv<S0, S1>, so each deduced from the other. A parameter that is an alias of a
dependent member type is a fresh unique type there now.

Test: test/cpp17/partial_ordering_non_deduced_alias_parameter.cpp.
