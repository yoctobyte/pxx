#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <tuple>
#include <type_traits>
// a class over a pointer to a class not defined yet (a PointerUnion-like
// member whose alias names a tuple of its arguments); the later class holds
// a vector of the first whose default size and base are chosen by
// sizeof (T). Naming Agg * made no instance of the vector before Val was
// complete: its base has its real size type, and N folds (llvm Evaluator.h)
template <size_t I, typename... Ts> using TypeAtIndex = std::tuple_element_t<I, std::tuple<Ts...>>;
template <typename... PTs> struct PointerUnion {
  using First = TypeAtIndex<0, PTs...>;
  void *p = nullptr;
};
template <class Size_T> struct SmallVectorBase {
  void *BeginX = nullptr;
  Size_T Size = 0, Capacity = 0;
  void *mallocForGrow(void *, size_t MinSize, size_t TSize, size_t &NewCapacity) {
    NewCapacity = MinSize < 4 ? 4 : MinSize;
    return std::malloc(NewCapacity * TSize);
  }
};
template <class T> using SmallVectorSizeType = std::conditional_t<sizeof(T) < 4 && sizeof(void *) >= 8, uint64_t, uint32_t>;
template <typename T> struct SmallVectorTemplateCommon : public SmallVectorBase<SmallVectorSizeType<T>> {
  void *getFirstEl() const { return nullptr; }
};
template <typename T> class SmallVectorTemplateBase : public SmallVectorTemplateCommon<T> {
public:
  T *mallocForGrow(size_t MinSize, size_t &NewCapacity) {
    return static_cast<T *>(SmallVectorBase<SmallVectorSizeType<T>>::mallocForGrow(this->getFirstEl(), MinSize, sizeof(T), NewCapacity));
  }
  void push_back(T &&Elt) {
    if (this->Size >= this->Capacity) {
      size_t nc;
      T *n = mallocForGrow(this->Size + 1, nc);
      for (size_t i = 0; i < this->Size; i++) n[i] = static_cast<T *>(this->BeginX)[i];
      std::free(this->BeginX);
      this->BeginX = n;
      this->Capacity = (decltype(this->Capacity))nc;
    }
    static_cast<T *>(this->BeginX)[this->Size++] = Elt;
  }
};
template <typename T, unsigned N> struct SmallVector;
template <typename T> struct DefaultInlined {
  static constexpr size_t PreferredInlineBytes = 64 - sizeof(SmallVector<T, 0>);
  static constexpr size_t value = PreferredInlineBytes / sizeof(T);
};
template <typename T, unsigned N = DefaultInlined<T>::value> struct SmallVector : public SmallVectorTemplateBase<T> {
  unsigned inlineN() const { return N; }
};
struct Ev {
  struct Agg;
  struct Val {
    PointerUnion<int, Agg *> V;
    int k = 0;
    int makeMutable();
  };
  struct Agg {
    SmallVector<Val> Elements;
  };
};
int Ev::Val::makeMutable() {
  Agg *A = new Agg();
  Val v;
  v.k = 5;
  A->Elements.push_back(static_cast<Val &&>(v));
  A->Elements.push_back(Val());
  int r = int(A->Elements.Size) * 10 + static_cast<Val *>(A->Elements.BeginX)[0].k;
  std::printf("%d %u %zu %zu\n", r, A->Elements.inlineN(), sizeof(A->Elements.Size), sizeof(Val));
  return r;
}
int main() { Ev::Val v; return v.makeMutable() == 25 ? 0 : 1; }
