// After #include <filesystem>, names are still g++'s: namespace std itself
// has no abi tag. Its `namespace std __attribute__ ((__visibility__
// ("default")))` used to take the cxx11 tag of the inline namespace
// <filesystem> opens a few lines down, so every function returning a std
// type was mangled with B5cxx11 in a file that included <filesystem>
// (cmake's cmProcessTools::RunProcess, returning a std::vector, undefined
// at link). The row compares the defined symbols of namespace mz, nm of
// `pxx -c` against `g++ -c`, then runs it.
#include <filesystem>
#include <stdio.h>
#include <string>
#include <vector>
namespace mz {
struct S { int a; };
struct T { static std::vector<S> R (int); };
std::vector<S> T::R (int n) { return std::vector<S> (n, S { 7 }); }
std::vector<int> ints (int n) { return std::vector<int> (n, 1); }
std::string str (int n) { return std::string (n, 'x'); }
std::filesystem::path pth (const char *s) { return std::filesystem::path (s); }
int count (const std::filesystem::path &p) { return (int) p.native ().size (); }
}
int main () {
  printf ("%d %d %d %d\n", (int) mz::T::R (3).size (), (int) mz::ints (2).size (),
          (int) mz::str (4).size (), mz::count (mz::pth ("a/b")));
  return 0;
}
