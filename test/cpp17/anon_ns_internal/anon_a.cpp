// anon_a.cpp and anon_b.cpp each have an unnamed namespace with the same
// names in it: each is that file's own (internal linkage), even when the
// objects are linked with --allow-multiple-definition
#include <string>
namespace {
int which() { return 1; }
struct Tag { std::string s; Tag() : s("a") {} };
Tag tag;
int counter = 10;
}
int a_value() { return which() * 100 + counter + (int)tag.s.size() + (tag.s == "a" ? 1000 : 0); }
