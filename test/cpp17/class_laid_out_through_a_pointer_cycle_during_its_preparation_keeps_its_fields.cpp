#include <cstdio>
#include <cstddef>
#include <set>
#include <string>
class Target;
class Item {
  std::string String;
public:
  Item() {}
  Item(Target const *t, std::string s) : String(s), Target_(t) {}
  Target const *Target_ = nullptr;
  std::string Feature;
  bool Cross = false;
  friend bool operator<(Item const &l, Item const &r) { return l.String < r.String; }
};
class ImplItem : public Item {
public:
  ImplItem();
  bool Check = false;
};
class Target {
public:
  std::set<Item> const &GetItems() const;
};
ImplItem::ImplItem() : Item() {}
static ImplItem NoItem;
int main() {
  std::printf("%zu %zu %d\n", sizeof(ImplItem), sizeof(Item), (int)NoItem.Check);
  ImplItem it;
  return it.Check ? 1 : 0;
}
