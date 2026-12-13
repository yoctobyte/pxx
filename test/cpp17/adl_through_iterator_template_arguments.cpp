// argument-dependent lookup takes the namespaces of a specialization's type
// arguments ([basic.lookup.argdep]/2.2): std::vector's iterator is
// __gnu_cxx::__normal_iterator<T *, std::vector<T>>, so an unqualified find
// (v.begin (), v.end (), x) is std::find (cmake cmCTest.cxx, cmComputeLinkDepends
// .cxx's for_each, cmDebuggerBreakpointManager.cxx's find_if)
#include <algorithm>
#include <vector>
#include <string>
#include <cstdio>
int main() {
  std::vector<std::string> v{"a", "--x", "b"};
  bool has = find(v.begin(), v.end(), "--x") != v.end();
  int n = 0;
  for_each(v.cbegin() + 1, v.cend(), [&n](const std::string &s) { n += (int)s.size(); });
  auto it = find_if(v.begin(), v.end(), [](const std::string &s) { return s == "b"; });
  std::printf("%d %d %d\n", has, n, (int)(it - v.begin()));
  return 0;
}
