# bug: a lambda's trailing `decltype (param...)` inside a function template: "`elt` was not declared"

llvm STLExtras.h make_first_range / make_second_range:

    template <typename ContainerTy> auto make_second_range(ContainerTy &&c) {
      using EltTy = decltype(*adl_begin(c));
      return llvm::map_range(std::forward<ContainerTy>(c),
          [](EltTy elt) -> typename detail::first_or_second_type<
                              EltTy, decltype((elt.second))>::type { ... });

While the template's body is instantiated (CxtSubstType0, CxiInBody), a
dependent decltype is cloned and resolved with CxiCurMapped, the current
point of the body; the lambda's parameter list is not part of that, so
`elt` was not declared (IntervalMap.cpp, ThreadPool.cpp). A decltype
written in a parameter list nested in the body (CpDecltypeScopeOf is a
cskFunc scope inside it) is now resolved in that list's clone
(CxiScope). The same shape outside a template already worked (cf.
bug-cxx17-trailing-return-parameter-in-lambda).

Test: cpp17/lambda_trailing_decltype_of_its_parameter_in_a_template.
