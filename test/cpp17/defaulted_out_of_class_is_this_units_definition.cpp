// leveldb's env.cc: `Env::Env () = default;`, `SequentialFile::~SequentialFile
// () = default;`. Defaulted at its out-of-class definition a special member
// is user-provided: this unit's external definition, and a virtual
// destructor defaulted so is the class's key function, so its vtable and
// type_info are exported here too. pxx took it as defaulted on the first
// declaration and emitted none of it. Checked with nm: the symbols below
// must be defined and global.
struct File {
  File ();
  virtual ~File ();
  virtual int Read () = 0;
};
struct Env { Env (); virtual ~Env (); int k = 7; };
File::File () = default;
File::~File () = default;
Env::Env () = default;
Env::~Env () = default;
// A copy or move constructor or assignment defaulted out of class is
// user-provided too: cmake's cmUVJobServerClient (`C::C (C &&) noexcept =
// default;`, a pimpl over unique_ptr<Impl>) was emitted static, or not at
// all, and ctest failed to link
#include <memory>
#include <string>
class P {
public:
  class Impl;
  P ();
  ~P ();
  P (P &&) noexcept;
  P &operator= (P &&) noexcept;
private:
  std::unique_ptr<Impl> p_;
};
class P::Impl { public: int v = 1; };
P::P () : p_ (new Impl) {}
P::~P () = default;
P::P (P &&) noexcept = default;
P &P::operator= (P &&) noexcept = default;
struct Q { std::string s; Q (); Q (const Q &); Q &operator= (const Q &); };
Q::Q () = default;
Q::Q (const Q &) = default;
Q &Q::operator= (const Q &) = default;
