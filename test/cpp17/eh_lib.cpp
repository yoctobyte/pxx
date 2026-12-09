#include <stdio.h>
#include <stdexcept>
#include <new>
int main() {
  try { throw std::runtime_error("boom"); } catch (const std::exception &e) { printf("1 %s\n", e.what()); }
  try { throw std::out_of_range("oor"); } catch (const std::logic_error &e) { printf("2 %s\n", e.what()); }
  try { std::__throw_length_error("len"); } catch (const std::length_error &e) { printf("3 %s\n", e.what()); }
  try { throw std::bad_alloc(); } catch (std::exception &e) { printf("4 %s\n", e.what()); }
  return 0;
}
