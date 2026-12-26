#include <cstdio>
// g++'s __has_feature / __has_extension (gcc 14 and later), as fmt's
// FMT_HAS_FEATURE(cxx_strong_enums) asks it in #if
int main() {
#ifndef __has_feature
  std::puts("no __has_feature");
#endif
#ifndef __has_extension
  std::puts("no __has_extension");
#endif
#if defined(__has_feature) && defined(__has_extension)
#if __has_feature(cxx_strong_enums)
  std::printf("cxx_strong_enums ");
#else
  std::printf("no-cxx_strong_enums ");
#endif
#if __has_feature(cxx_rtti)
  std::printf("cxx_rtti ");
#else
  std::printf("no-cxx_rtti ");
#endif
#if __has_feature(cxx_exceptions)
  std::printf("cxx_exceptions ");
#else
  std::printf("no-cxx_exceptions ");
#endif
#if __has_feature(__cxx_variadic_templates__)
  std::printf("__cxx_variadic_templates__ ");
#else
  std::printf("no-__cxx_variadic_templates__ ");
#endif
#if __has_feature(cxx_variable_templates)
  std::printf("cxx_variable_templates ");
#else
  std::printf("no-cxx_variable_templates ");
#endif
#if __has_feature(c_atomic)
  std::printf("c_atomic ");
#else
  std::printf("no-c_atomic ");
#endif
#if __has_feature(address_sanitizer)
  std::printf("address_sanitizer ");
#else
  std::printf("no-address_sanitizer ");
#endif
#if __has_feature(nonsense)
  std::printf("nonsense ");
#else
  std::printf("no-nonsense ");
#endif
#if __has_extension(cxx_lambdas)
  std::printf("cxx_lambdas ");
#else
  std::printf("no-cxx_lambdas ");
#endif
#if __has_extension(gnu_asm_goto_with_outputs)
  std::printf("gnu_asm_goto_with_outputs ");
#else
  std::printf("no-gnu_asm_goto_with_outputs ");
#endif
#if __has_extension(cxx_strong_enums)
  std::printf("cxx_strong_enums ");
#else
  std::printf("no-cxx_strong_enums ");
#endif
#endif
  std::puts("");
}
