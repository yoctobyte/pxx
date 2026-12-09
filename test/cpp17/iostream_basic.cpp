// <iostream> end to end against the system libstdc++.so. Reaching it took:
// a reference bound to a built-in assignment (std::operator|= on
// _Ios_Iostate), va_list and __builtin_vsnprintf in the emitted C
// (__convert_from_v), __builtin_memchr (char_traits) and the vtable of an
// implicit template instance whose key function is out of class
// (std::__numpunct_cache<char>), which libstdc++.so does not export.
// Not yet here: `<< true` (num_put::do_put(bool), an operator= in
// locale_facets.tcc) and a std::string from a literal (the _Alloc()
// default argument).
#include <iostream>
int main() {
  std::cout << "n=" << 42 << ' ' << 2.5 << ' ' << "abc" << ' ' << -7L << std::endl;
  std::cout << std::hex << 255 << std::dec << ' ' << 1.0 / 3 << '\n';
  std::cerr << "to stderr" << std::endl;
  return 0;
}
