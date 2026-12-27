#include <cstdio>
#include <list>
#include <vector>
// std::list of a class declared but not yet defined, as a member of a
// class that the element then holds a vector of (clang Format
// UnwrappedLineParser.h: UnwrappedLine's std::list<UnwrappedLineNode>
// Tokens, UnwrappedLineNode's SmallVector<UnwrappedLine, 0> Children;
// C: "no member named 'Children'"), with a list iterator of the class
// named while it is incomplete (Macros.h's MacroCallReconstructor::Expansion)
struct Node;
struct Expansion { int ID; std::list<Node>::iterator SpelledI, SpelledE; };
struct Line {
  std::list<Node> Tokens;
  int Level = 0;
};
struct Node {
  int Tok;
  std::vector<Line> Children;
  Node(int t) : Tok(t) {}
};
int main() {
  Expansion x{9, {}, {}};
  Line l;
  l.Tokens.emplace_back(3);
  l.Tokens.back().Children.push_back(Line());
  l.Tokens.back().Children[0].Tokens.emplace_back(4);
  l.Tokens.back().Children[0].Level = 2;
  std::printf("%d %zu %d %d\n", l.Tokens.front().Tok, l.Tokens.front().Children.size(),
              l.Tokens.front().Children[0].Tokens.front().Tok, l.Tokens.front().Children[0].Level);
  x.SpelledI = l.Tokens.begin();
  std::printf("%d %d\n", x.ID, x.SpelledI->Tok);
}
