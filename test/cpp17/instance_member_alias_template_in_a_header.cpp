// A std::function built from a lambda inside a member of a class from a
// header: std::function's constructor template names its member alias
// template _Handler<_Functor>, whose pattern uses the class's own
// parameters. pxx analysed that body with no binding for them and said
// "a dependent name outside a template instantiation" (cmake's
// cmArgumentParser.h, cmFileCommand.cxx and two more units).
#include <stdio.h>
#include "instance_member_alias_template_in_a_header.h"
struct U : public Parser<void> {
  int missing = 0;
  std::optional<std::string> opt;
  void B () {
    this->BindKeywordMissingValue ([this] (AP::Instance &, std::string_view k) { missing = (int) k.size (); });
    this->Bind ("OPT", opt);
  }
};
int main () {
  U u;
  u.B ();
  int a = u.Run ("OPT");
  int b = u.Run ("NOPE");
  printf ("%d %d %d %d\n", a, b, u.missing, u.opt.has_value () ? 1 : 0);
  return 0;
}
