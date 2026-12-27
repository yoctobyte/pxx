#include <cstdio>
// a class whose base is a template parameter (IRAttribute<K, BaseType>),
// BaseType a wrapper over the real base and a state: members of the state
// and the real base's base reached from a class two levels down, and *this
// passed as the base's base (llvm Attributor: AAAlignCallSiteArgument,
// IRPosition, indicatePessimisticFixpoint)
struct IRPosition { int kind = 3; };
struct AbstractState { virtual ~AbstractState() = default; virtual int indicatePessimisticFixpoint() = 0; };
template <class T> struct IntegerStateBase : AbstractState {
  T Known = 0;
  int indicatePessimisticFixpoint() override { return int(Known) + 100; }
};
template <class T, T Best> struct IncIntegerState : IntegerStateBase<T> {};
struct AbstractAttribute;
struct AADepGraphNode { operator AbstractAttribute *(); };
struct AbstractAttribute : IRPosition, AADepGraphNode { virtual ~AbstractAttribute() = default; };
AADepGraphNode::operator AbstractAttribute *() { return static_cast<AbstractAttribute *>(this); }
static int simplified(const AbstractAttribute *aa) { return aa->kind * 10; }
template <class StateTy, class BaseType> struct StateWrapper : BaseType, StateTy {};
template <int AK, class BaseType, class Derived> struct IRAttribute : BaseType {
  int ak() const { return AK; }
};
struct AAAlign : IRAttribute<7, StateWrapper<IncIntegerState<unsigned long, 64>, AbstractAttribute>, AAAlign> {};
struct AAAlignImpl : AAAlign {};
struct AAAlignFloating : AAAlignImpl {
  int update(bool bad) { return bad ? indicatePessimisticFixpoint() : int(Known); }
};
static int kindOf(const IRPosition &p) { return p.kind; }
struct AAAlignCallSiteArgument : AAAlignFloating {
  int run() { Known = 5; return kindOf(*this) * 1000 + update(true) + ak(); }
  IRPosition pos() { return IRPosition(*this); }
  int simp() { return simplified(*this); }
};
int main() {
  AAAlignCallSiteArgument a;
  std::printf("%d %d %d\n", a.run(), a.pos().kind, a.simp());
}
