// equal to g++ (gcc's gcov.cc): a template-id naming a member template finds
// the template, not an instance of it the scope already holds under that name
// (__alloc_traits<A>::rebind<_Val> was rebind<_Rb_tree_node>, so map's
// _Node_traits took its primary and operator[] found no _M_emplace_hint_unique)
#include <map>
#include <vector>
#include <algorithm>
#include <cstdio>
using namespace std;
struct function_info { unsigned start_line; };
struct function_line_start_cmp {
  bool operator() (const function_info *a, const function_info *b) const { return a->start_line < b->start_line; }
};
struct source_info {
  vector<function_info *> functions;
  vector<vector<function_info *> *> line_to_function_map;
  void add_function (function_info *fn);
  vector<function_info *> *get_functions_at_location (unsigned line_num) const;
};
void source_info::add_function (function_info *fn) {
  functions.push_back (fn);
  if (fn->start_line >= line_to_function_map.size ()) line_to_function_map.resize (fn->start_line + 1);
  vector<function_info *> **slot = &line_to_function_map[fn->start_line];
  if (*slot == NULL) *slot = new vector<function_info *> ();
  (*slot)->push_back (fn);
}
vector<function_info *> *source_info::get_functions_at_location (unsigned line_num) const {
  if (line_num >= line_to_function_map.size ()) return NULL;
  vector<function_info *> *slot = line_to_function_map[line_num];
  if (slot != NULL) std::sort (slot->begin (), slot->end (), function_line_start_cmp ());
  return slot;
}
static map<unsigned, function_info *> ident_to_fn;
int main () {
  function_info a {3}, b {3};
  source_info s; s.add_function (&a); s.add_function (&b);
  ident_to_fn[7] = &a;
  printf ("%zu %zu %u\n", s.get_functions_at_location (3)->size (), ident_to_fn.size (), ident_to_fn[7]->start_line);
  return 0;
}
