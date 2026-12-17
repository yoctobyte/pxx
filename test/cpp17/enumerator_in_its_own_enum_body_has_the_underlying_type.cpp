// Inside its own enum's body an enumerator has the underlying type (int
// when it is not fixed), not the enum's ([dcl.enum]/5): an initializer
// `owner_read | owner_write` is the built-in |, even with an
// operator| (perms, perms) declared after the enum. The shape of llvm
// sys::fs::perms, whose owner_all | group_all default argument gave
// create_directory the mode 000.
#include <cstdio>
enum perms { owner_read = 0400, owner_write = 0200, owner_exe = 0100,
             owner_all = owner_read | owner_write | owner_exe,
             group_all = 070, all_rw = owner_read | owner_write | 060 };
inline perms operator|(perms l, perms r) {
  return static_cast<perms>(static_cast<unsigned short>(l) | static_cast<unsigned short>(r));
}
enum small : unsigned short { s1 = 1, s2 = 2, s3 = s1 | s2, s4 = s3 << 2 };
inline small operator|(small, small) { return s1; }
enum class flags : unsigned char { a = 1, b = 4, ab = a | b, shifted = ab << 1 };
static int mk(perms p = owner_all | group_all) { return (int)p; }
int main() {
  std::printf("%o %o %o %o\n", (int)owner_all, (int)all_rw, mk(), (int)(owner_exe | group_all));
  std::printf("%d %d %d %d %d\n", (int)s3, (int)s4, (int)(s1 | s2), (int)flags::ab, (int)flags::shifted);
}
