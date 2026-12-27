#include <cstdio>
// a class's injected name qualified by the class names the class
// (llvm-mca TimelineView.cpp: TimelineView::DisplayChar::DisplayChar::Executed)
struct View {
  struct Chars { static const char Exec = 'E', Wait = '='; };
  struct Node { int v; static int make() { return 5; } };
};
int main() {
  char a = View::Chars::Chars::Exec;
  char b = View::Chars::Chars::Chars::Wait;
  View::Node n{4};
  std::printf("%c%c %d %d\n", a, b, n.v, View::Node::Node::make());
}
