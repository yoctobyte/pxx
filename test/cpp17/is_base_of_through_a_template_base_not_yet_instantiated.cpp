// std::is_base_of through a base written as a template-id that is not
// instantiated yet: the walk had no class for it, so the answer was false
// (and memoized as false by an early trait use). llvm formatv picked
// missing_format_adapter for an adapter type and crashed.
#include <cstdio>
#include <type_traits>
struct adapter { virtual ~adapter() = default; };
template <class T> class Adapter : public adapter { protected: explicit Adapter(T i) : Item(i) {} T Item; };
template <class T> class Plain : public adapter { };
struct F : Adapter<int> { F(int n) : Adapter<int>(n) {} };
struct G : Plain<int> { };
struct H : adapter { };
namespace { struct K : Adapter<long> { K() : Adapter<long>(1) {} }; }
namespace lib {
struct fmt_adapter { virtual ~fmt_adapter() = default; virtual int fmt() = 0; };
template <class T> class FormatAdapter : public fmt_adapter { protected: explicit FormatAdapter(T &&i) : Item(static_cast<T &&>(i)) {} T Item; };
template <class T> struct member : std::integral_constant<bool, std::is_base_of_v<fmt_adapter, std::remove_reference_t<T>>> {};
template <class T> struct missing : std::integral_constant<bool, !member<T>::value> {};
template <class T> std::enable_if_t<member<T>::value, int> pick(T &&) { return 1; }
template <class T> std::enable_if_t<missing<T>::value, int> pick(T &&) { return 2; }
}
namespace {
struct Fmt : lib::FormatAdapter<int> { Fmt(int n) : lib::FormatAdapter<int>(static_cast<int &&>(n)) {} int fmt() override { return 1; } };
static_assert(lib::member<Fmt>::value, "an early use of the trait");
}
int main() {
  std::printf("%d %d %d %d\n", (int)std::is_base_of_v<adapter, F>, (int)std::is_base_of_v<adapter, G>, (int)std::is_base_of_v<adapter, H>, (int)std::is_base_of_v<adapter, K>);
  std::printf("%d %d %d\n", (int)std::is_base_of<adapter, F>::value, (int)__is_base_of(adapter, F), (int)std::is_base_of_v<Adapter<int>, F>);
  Fmt f(1);
  std::printf("%d %d\n", lib::pick(Fmt(1)), lib::pick(f));
}
