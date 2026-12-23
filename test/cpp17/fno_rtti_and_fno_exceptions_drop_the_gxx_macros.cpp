// -fno-rtti and -fno-exceptions drop __GXX_RTTI/__cpp_rtti and
// __EXCEPTIONS/__cpp_exceptions, as g++ does (googletest under -fno-rtti read
// GTEST_HAS_RTTI as 1 and dynamic_cast crashed: leveldb_tests)
#include <cstdio>
int main () { std::printf ("macros:");
#ifdef __GXX_RTTI
 std::printf ("rtti ");
#endif
#ifdef __cpp_rtti
 std::printf ("cpp_rtti ");
#endif
#ifdef __EXCEPTIONS
 std::printf ("exc ");
#endif
#ifdef __cpp_exceptions
 std::printf ("cpp_exc ");
#endif
 std::printf ("\n"); }
