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
