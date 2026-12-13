// a class derived from an abstract base is copy- and move-constructible:
// the abstract class is only a base subobject there (LLVM's formatv
// adapters on format_adapter, put in a tuple by std::make_tuple)
#include <cstdio>
#include <tuple>
#include <type_traits>
#include <utility>
struct base {
  virtual void anchor () {}
protected:
  virtual ~base () = default;
public:
  virtual int format () = 0;
};
template <typename T> class adapter : public base {
  T Item;
public:
  explicit adapter (T &&Item) : Item (std::forward<T> (Item)) {}
  int format () override { return (int) sizeof (Item); }
};
template <typename T> adapter<T> build (T &&Item) { return adapter<T> (std::forward<T> (Item)); }
struct B1 { virtual int f () = 0; };
struct D1 : B1 { int x = 3; int f () override { return x; } };
#define M(T) (int) std::is_move_constructible<T>::value
#define C(T) (int) std::is_copy_constructible<T>::value
int main () {
  int five = 5;
  auto t = std::make_tuple (build (5), build (five), build ("x"));
  D1 d;
  D1 e (d);
  printf ("%d %d %d | %d %d %d %d %d %d\n", std::get<0> (t).format (), std::get<1> (t).format (), std::get<2> (t).format (),
          M (D1), C (D1), M (adapter<int>), M (B1), C (B1), (int) std::is_abstract<B1>::value);
  return e.f () == 3 ? 0 : 1;
}
