/* gnu89: a plain inline definition is external, an extern inline one is not.
   feature-c-std-c89-and-gnu89 */
inline int plain (int a) { return a + 1; }
extern inline int ext (int a) { return a + 2; }
static inline int sta (int a) { return a + 3; }
int use (int a) { return plain (a) + sta (a) + ext (a); }
