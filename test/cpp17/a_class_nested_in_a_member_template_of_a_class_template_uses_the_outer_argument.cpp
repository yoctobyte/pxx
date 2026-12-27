#include <cstdio>
#include <memory>
#include <utility>
// a class nested in a member class template of a class template uses the
// outer template's parameter (googlemock's ReturnAction<R>::Impl<U>::State,
// `explicit State (const R &in) : input_value (in), ...`)
struct Info { int frames[4] = {1, 2, 3, 4}; int n = 2; };
template <class R> class Ret {
public:
  explicit Ret(R v) : value_(std::move(v)) {}
  template <class U> U get() const { return Impl<U>(value_)(); }
  template <class U> U take() && { return Impl<U>(std::move(value_))(); }
private:
  template <class U> class Impl {
  public:
    explicit Impl(R &&in) : state_(new State(std::move(in))) {}
    explicit Impl(const R &in) : state_(new State(in)) {}
    U operator()() const { return state_->value; }
  private:
    struct State {
      explicit State(const R &in) : input_value(in), value(input_value) {}
      explicit State(R &&in) : input_value(std::move(in)), value(input_value) {}
      R input_value;
      U value;
    };
    const std::shared_ptr<State> state_;
  };
  R value_;
};
int main() {
  Info i;
  i.n = 7;
  Ret<Info> r(i);
  Info a = r.get<Info>();
  Info b = std::move(r).take<Info>();
  std::printf("%d %d %d\n", a.n, b.n, b.frames[3]);
}
