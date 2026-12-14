// A class without a user constructor whose member initializer makes a
// temporary (`std::string mode = "never"` builds an allocator for the
// call): its implicit default constructor is emitted out of line, and the
// temporary's destructor belongs in it. pxx left it on the caller's
// full-expression list, so the caller destroyed a t0 it did not declare
// and the emitted C did not compile (cmake's dap::ExceptionInfoResponse in
// cmDebuggerExceptionManager::HandleExceptionInfoRequest).
#include <stdio.h>
#include <string>
#include <optional>
struct Response {
  std::string mode = "never";
  std::optional<std::string> description;
  std::string id;
};
static Response make (bool hit) {
  Response r;
  if (hit) { r.id = "e1"; r.mode = "always"; r.description = "boom"; }
  return r;
}
int main () {
  Response a = make (false), b = make (true);
  printf ("%s %d %s | %s %s %s\n", a.mode.c_str (), (int) a.description.has_value (), a.id.c_str (),
          b.mode.c_str (), b.description->c_str (), b.id.c_str ());
}
