// a member of a class template defined out of the class, where the
// class's only parameters are template template parameters
// (`template <template <...> class OT> int *bj<OT>::first ()`, the shape
// of nlohmann/json's basic_json<ObjectType, ArrayType, ...>). bj<OT> named
// a concrete instance and not the pattern, and the body was analysed as
// plain code: "member access on a non-class (OT<...>)". With an ordinary
// type parameter beside OT it already worked.
#include <cstdio>
#include <map>
#include <string>
template <typename K, typename V, typename... R> struct mp {
  V v;
  V *begin () { return &v; }
};
template <template <typename, typename, typename...> class OT = mp>
struct bj {
  using object_t = OT<int, int>;
  object_t *object;
  int *first ();
  int twice () const;
};
template <template <typename, typename, typename...> class OT>
int *bj<OT>::first () { return object->begin (); }
template <template <typename, typename, typename...> class OT>
int bj<OT>::twice () const { return 2 * *object->begin (); }

template <template <typename, typename, typename...> class OT, template <typename> class AT>
struct two {
  OT<std::string, int> m;
  AT<int> a;
  int count () const;
};
template <template <typename, typename, typename...> class OT, template <typename> class AT>
int two<OT, AT>::count () const { return (int) m.size () * 10 + a.v; }
template <typename T> struct box { T v; };

int main () {
  bj<>::object_t m {7};
  bj<> j {&m};
  bj<mp> k {&m};
  two<std::map, box> t {{{"a", 1}, {"b", 2}}, {3}};
  std::printf ("%d %d %d\n", *j.first (), k.twice (), t.count ());
  return 0;
}
