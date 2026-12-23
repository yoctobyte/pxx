// smoke.cc: what the g++ 4.7.4 that pxx built must compile, link (pxx
// --link, crtl, libstdc++) and run: iostream, string, vector, map,
// algorithm, a virtual call, a template, static construction.
#include <algorithm>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

struct Shape {
  virtual ~Shape() {}
  virtual int area() const = 0;
};
struct Rect : Shape {
  int w, h;
  Rect(int a, int b) : w(a), h(b) {}
  int area() const { return w * h; }
};

template <typename T> T sum(const std::vector<T> &v) {
  T s = T();
  for (size_t i = 0; i < v.size(); i++) s += v[i];
  return s;
}

static std::string greeting("static ctor");

int main() {
  std::vector<int> v;
  for (int i = 10; i > 0; i--) v.push_back(i * 7 % 11);
  std::sort(v.begin(), v.end());
  std::map<std::string, int> m;
  m["two"] = 2;
  m["one"] = 1;
  m["three"] = 3;
  std::ostringstream os;
  for (std::map<std::string, int>::const_iterator it = m.begin(); it != m.end(); ++it)
    os << it->first << '=' << it->second << ' ';
  Rect r(6, 7);
  const Shape &s = r;
  std::cout << greeting << ' ' << sum(v) << ' ' << v.front() << '-' << v.back() << ' '
            << os.str() << s.area() << std::endl;
  return 0;
}
