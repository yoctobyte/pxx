// `using SuperClass::set_size;` was bound while VI<unique_ptr<RG>> was
// cloned, before VB<SzT<T>>'s sizeof (T) folded (RG's bound calls a
// constexpr function over an initializer_list, not run yet then): the
// base resolved later was another VB instance, and this->set_size had
// no viable candidate (llvm SmallVectorImpl, MaterializationUtils.cpp).
#include <cstdio>
#include <initializer_list>
#include <memory>
#include <type_traits>
constexpr unsigned long mx(std::initializer_list<unsigned long> l) { return *l.begin(); }
struct RG { char b[mx({sizeof(long)})]; int k = 4; };
template <class Size_T> struct VB {
  Size_T Size = 0;
  unsigned long size() const { return Size; }
protected:
  void set_size(unsigned long N) { Size = static_cast<Size_T>(N); }
};
template <class T> using SzT = std::conditional_t<sizeof(T) < 4, unsigned long, unsigned>;
template <class T, bool = std::is_trivially_destructible<T>::value>
struct TB : VB<SzT<T>> {};
template <class T> struct VI : TB<T> {
  using SuperClass = TB<T>;
protected:
  using SuperClass::set_size;
public:
  template <typename... A> void emplace_back(A &&...) { this->set_size(this->size() + 1); }
};
int main() { VI<std::unique_ptr<RG>> v; v.emplace_back(); v.emplace_back(); std::printf("%d %d\n", (int)v.size(), (int)sizeof(RG)); }
