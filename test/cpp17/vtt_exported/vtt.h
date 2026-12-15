// D has a virtual base, so it has a VTT; its key function D::f is in
// vtt_home.cpp, and vtt_user.cpp builds and destroys D inline
#include <string>
struct B { virtual ~B() = default; std::string s = "b"; };
struct M : virtual B { virtual int f(); };
struct D : M { int f() override; };
