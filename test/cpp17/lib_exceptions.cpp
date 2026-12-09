#include <stdio.h>
#include <new>
#include <stdexcept>
struct Mine : std::runtime_error { Mine() : std::runtime_error("mine") {} };
static void show(const std::exception &e) { printf("%s\n", e.what()); }
int main() {
  std::bad_alloc b; show(b);
  try { throw std::length_error("len"); } catch (const std::logic_error &e) { printf("logic %s\n", e.what()); }
  try { throw Mine(); } catch (const std::exception &e) { printf("exc %s\n", e.what()); }
  try { throw std::out_of_range("oor"); } catch (const std::runtime_error &) { printf("wrong\n"); } catch (const std::exception &e) { printf("right %s\n", e.what()); }
  return 0;
}
