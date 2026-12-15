#include <string>
#include <cstdio>
struct V {
  virtual ~V() {}
  virtual std::string dir() const = 0;
  virtual int k() const { return 1; }
  void run() { std::printf("%s %d\n", dir().c_str(), k()); }
  std::string vname = "v";
};
struct A : virtual V {
  void gen() { run(); }
  int a = 5;
};
struct B : virtual V {
  std::string dir() const override { return this->d; }
  int k() const override { return b; }
  int b = 7;
  std::string d = "bdir";
};
struct C : public A, public B {
  C() {}
};
int main() {
  C c;
  c.gen();
  V *v = &c;
  std::printf("%s %d\n", v->dir().c_str(), v->k());
  B *pb = &c;
  std::printf("%s\n", pb->dir().c_str());
  return 0;
}
