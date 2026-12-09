// A local class deriving from a base with a virtual destructor, inside a
// member function defined out of class (gcc analyzer/program-state.cc:
// program_state::on_edge's my_path_context). Its implicit destructor sits
// in the vtable, and was referenced but never emitted.
#include <stdio.h>
struct path_context {
  virtual ~path_context() { printf("~path_context\n"); }
  virtual void terminate_path() = 0;
  virtual bool terminate_path_p() const = 0;
};
struct state {
  int n;
  bool on_edge(int k);
};
bool state::on_edge(int k) {
  class my_path_context : public path_context {
  public:
    my_path_context(bool &terminated) : m_terminated(terminated) {}
    void terminate_path() final override { m_terminated = true; }
    bool terminate_path_p() const final override { return m_terminated; }
    bool &m_terminated;
  };
  bool terminated = false;
  my_path_context ctxt(terminated);
  path_context *p = &ctxt;
  if (k > n) p->terminate_path();
  return p->terminate_path_p();
}
int main() {
  state s = {3};
  int a = s.on_edge(5), b = s.on_edge(1);
  printf("%d %d\n", a, b);
  return 0;
}
