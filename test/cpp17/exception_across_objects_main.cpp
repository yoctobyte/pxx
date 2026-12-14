// a C++ program of two objects compiled with exceptions: each object
// carries pxx's C++ runtime, whose weak definitions and one state fold
// into one copy at link time. A throw in one object is caught in the
// other, and an uncaught count, a rethrow and a nested try see one state
// (fmt's format_error thrown in format.cc and caught in the user's unit;
// the runtime's state was static, one per object, and the copies'
// definitions collided at link time). The other half:
// exception_across_objects_lib.cpp
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
std::string lib_format (int k);
void lib_rethrow_through (int k);
int lib_catch_from_main (void (*f) ());
static void thrower () { throw std::runtime_error ("from main"); }
int main () {
  for (int k = 0; k < 3; k++) {
    try { std::printf ("%s\n", lib_format (k).c_str ()); }
    catch (const std::invalid_argument &e) { std::printf ("invalid: %s\n", e.what ()); }
    catch (const std::exception &e) { std::printf ("other: %s\n", e.what ()); }
  }
  try { lib_rethrow_through (5); }
  catch (int v) { std::printf ("int %d, uncaught %d\n", v, std::uncaught_exceptions ()); }
  std::printf ("lib caught %d\n", lib_catch_from_main (thrower));
  return 0;
}
