#include <cstdio>
#include <cstdint>
#include <type_traits>
#include <utility>
struct V; struct I;
struct VAC { V *v; const I *i; };
enum VS : uint8_t { Intra = 1 };
template <class Size_T> struct VB { void *B; Size_T Size = 0, Cap = 0; };
template <class T> using SzT = std::conditional_t<sizeof(T) < 4, unsigned long, unsigned>;
template <class T> struct VC : VB<SzT<T>> { T *data() { return (T *)this->B; } };
template <class T, unsigned N> struct SV : VC<T> { alignas(T) char Inl[N * sizeof(T)]; };
struct AbstractAttribute;
struct AbstractState { };
template <typename StateTy, typename BaseType> struct StateWrapper : public BaseType, public StateTy { };
template <typename M> struct PVS : AbstractState { SV<M, 8> Set; };
using PS = PVS<std::pair<VAC, VS>>;
struct AbstractAttribute { virtual ~AbstractAttribute() {} };
struct AAPV : public StateWrapper<PS, AbstractAttribute> {
  using Base = StateWrapper<PS, AbstractAttribute>;
};
int main() { std::printf("%d %d\n", (int)sizeof(PS), (int)sizeof(AAPV)); }
