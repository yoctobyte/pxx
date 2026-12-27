#include <cstdio>
#include <map>
#include <string>
// a class holding a map whose mapped type is a map over the class itself,
// still incomplete there (llvm SampleProf.h FunctionSamples' CallsiteSamples):
// std::pair<const int, std::map<std::string, FS>>, made while that inner map
// was still being instantiated, kept its second a template-id (the miss was
// memoized), so the pair had no size, a copy of it found no constructor and
// m[k][s] was a subscript of a non-array
struct FS;
using FSMap = std::map<std::string, FS>;
struct FS {
  int total = 0;
  std::map<int, FSMap> callsites;
  const FSMap *find(int line) const {
    auto it = callsites.find(line);
    return it == callsites.end() ? nullptr : &it->second;
  }
  int sum() const {
    int s = total;
    for (const auto &c : callsites)
      for (const auto &f : c.second) s += f.second.sum();
    return s;
  }
};
int main() {
  FS a; a.total = 3;
  FS b; b.total = 4;
  b.callsites[2]["x"].total = 5;
  a.callsites[7]["f"] = b;
  a.callsites[7]["g"].total = 6;
  FSMap copy = a.callsites[7];
  std::printf("%d %d %d %d %d\n", a.sum(), (int)a.find(7)->size(), a.find(8) ? 1 : 0, copy["f"].sum(),
              (int)(sizeof(std::pair<const int, FSMap>) == sizeof(FSMap) + alignof(FSMap)));
}
