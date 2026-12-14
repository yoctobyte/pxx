// Out-of-class explicit specializations of overloaded static member
// templates (cmake's cmList::TransformSelector::New<AT>): each one is
// chained to the template whose type it has, the return type written
// with the class's qualified name, and is static like its template.
#include <stdio.h>
#include <memory>
#include <string>
#include <vector>
struct L {
  struct Sel {
    struct AT; struct REGEX;
    virtual ~Sel () = default;
    virtual int tag () = 0;
    template <typename Type> static std::unique_ptr<Sel> New (std::vector<int> const &);
    template <typename Type> static std::unique_ptr<Sel> New (std::string const &);
    template <typename Type> static std::unique_ptr<Sel> New (std::string &&);
   private:
    static std::unique_ptr<Sel> NewAT (std::vector<int> const &v);
    static std::unique_ptr<Sel> NewREGEX (std::string const &s);
  };
};
struct ATSel : L::Sel { int n; ATSel (int k) : n (k) {} int tag () override { return n; } };
struct RxSel : L::Sel { std::string s; RxSel (std::string k) : s (std::move (k)) {} int tag () override { return 100 + (int) s.size (); } };
std::unique_ptr<L::Sel> L::Sel::NewAT (std::vector<int> const &v) { return std::unique_ptr<Sel> (new ATSel ((int) v.size ())); }
std::unique_ptr<L::Sel> L::Sel::NewREGEX (std::string const &s) { return std::unique_ptr<Sel> (new RxSel (s)); }
template <> inline std::unique_ptr<L::Sel> L::Sel::New<L::Sel::AT> (std::vector<int> const &v) { return L::Sel::NewAT (v); }
template <> inline std::unique_ptr<L::Sel> L::Sel::New<L::Sel::REGEX> (std::string const &s) { return L::Sel::NewREGEX (s); }
template <> inline std::unique_ptr<L::Sel> L::Sel::New<L::Sel::REGEX> (std::string &&s) { return L::Sel::NewREGEX (s + "!"); }
int main () {
  std::vector<std::string> args{ "abc", "de" };
  std::unique_ptr<L::Sel> sel;
  sel = L::Sel::New<L::Sel::REGEX> (args[0]);
  int a = sel->tag ();
  sel = L::Sel::New<L::Sel::AT> (std::vector<int>{ 1, 2, 3 });
  int b = sel->tag ();
  sel = L::Sel::New<L::Sel::REGEX> (std::string ("xy"));
  printf ("%d %d %d\n", a, b, sel->tag ());
}
