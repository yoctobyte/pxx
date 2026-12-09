// A mem-initializer that names a template-id base, the instance being a
// partial specialization's: gcc's `function_summary<thunk_info *> (table,
// ggc)` and `auto_vec <cpp_string> (alloc)` ("a mem-initializer names a
// non-class": the template-id was never resolved to its instance).
#include <stdio.h>

template <class T> class function_summary;
template <class T> class function_summary<T *> {
public:
  int v;
  function_summary(int a, bool) : v(a) {}
};
struct thunk_info {};
class thunk_infos_t : public function_summary<thunk_info *> {
public:
  thunk_infos_t(int a, bool g) : function_summary<thunk_info *>(a, g) {}
};

template <class T, int N = 0> class auto_vec;
template <class T> class auto_vec<T, 0> { public: int n; auto_vec(int a) : n(a) {} };
class auto_cpp_string_vec : public auto_vec<int> {
public:
  auto_cpp_string_vec(int alloc) : auto_vec<int>(alloc) {}
};

int main() {
  thunk_infos_t t(7, true);
  auto_cpp_string_vec a(3);
  printf("%d %d\n", t.v, a.n);
  return 0;
}
