// the other half of exception_across_objects_main.cpp
#include <stdexcept>
#include <string>
std::string lib_format (int k) {
  if (k == 1) throw std::invalid_argument ("bad k " + std::to_string (k));
  if (k == 2) throw std::out_of_range ("k out of range");
  return "ok " + std::to_string (k);
}
void lib_rethrow_through (int k) {
  try { throw k; }
  catch (...) { throw; }
}
int lib_catch_from_main (void (*f) ()) {
  try { f (); }
  catch (const std::runtime_error &e) { return (int) std::string (e.what ()).size (); }
  return -1;
}
