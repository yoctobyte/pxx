// A pointer-to-member template argument naming a member of the enclosing
// class template through its injected name (`read_key<&reader::get_key>`
// inside reader<J>) kept the pattern's member: the pattern's get_key was
// called, its `string_t &` parameter still the dependent J::string_t
// (nlohmann binary_reader's read_object_key<&binary_reader::
// get_cbor_object_key>, "a cast to a scalar type needs a scalar operand").
// It names the instance's member now. (pxx2's repro.) A pointer to a data
// member as the argument folded to the number 0, its offset as a value, so
// `this->*M` read the first member and every such instance was the same;
// it is the member now, mangled XadL_Z...E as g++ does.
#include <cstdio>
#include <string>
template <class J> struct reader {
  using string_t = typename J::string_t;
  int n = 0;
  string_t last;
  int iv = 5;
  bool get_key (string_t &r) { r = "k" + std::to_string (++n); return true; }
  bool get_key2 (string_t &r) { r = "z"; return false; }
  template <bool (reader::*Get) (string_t &)> bool read_key (string_t &key) { key.clear (); return (this->*Get) (key); }
  template <string_t reader::*M> const string_t &field () { return this->*M; }
  bool run (string_t &k) { bool a = read_key<&reader::get_key> (k); last = k; return a; }
  bool run2 (string_t &k) { return read_key<&reader<J>::get_key2> (k); }
  const string_t &lastf () { return field<&reader::last> (); }
  template <int reader::*M> int fi () { return this->*M; }
  int g () { return fi<&reader::iv> () + fi<&reader::n> () * 10; }
};
struct J { using string_t = std::string; };
int main () {
  reader<J> r; std::string k, z;
  r.run (k); r.run (k);
  bool b = r.run2 (z);
  std::printf ("%s %s %d %s %d\n", k.c_str (), z.c_str (), (int) b, r.lastf ().c_str (), r.g ());
}
