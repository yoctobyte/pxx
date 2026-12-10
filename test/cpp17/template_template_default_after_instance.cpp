// A class template whose template template parameter has a default
// (`Allocator = xcallocator`), used with only its first argument after an
// instance of the default template exists, its out-of-line members naming
// the later parameters (`Lazy`). In gcc cfghooks.cc the default's name
// found the instance, which instantiation entered under the template's
// name, so the default was not completable, the instance kept its one
// written argument, and `Lazy` was undeclared. This file gets the template
// at parse time, so it covers the path, not the original trigger.
#include <stdio.h>
#include <stdlib.h>
template <typename Type> struct xcallocator { static Type *data (size_t n); static void data_free (Type *m); };
template <typename Type> inline Type *xcallocator <Type>::data (size_t n) { return (Type *) calloc (n, sizeof (Type)); }
template <typename Type> inline void xcallocator <Type>::data_free (Type *m) { free (m); }
struct early { int k; };
static early *warm = xcallocator<early>::data (1);
template <typename D, bool Lazy = false, template <typename T> class Allocator = xcallocator> class htab {
 public: htab (); ~htab () { free (m_entries); } int find (int k); int *m_entries; };
template <typename D, bool Lazy, template <typename T> class Allocator> htab<D, Lazy, Allocator>::htab () : m_entries (Lazy ? nullptr : Allocator<int>::data (4)) {}
template <typename D, bool Lazy, template <typename T> class Allocator> int htab<D, Lazy, Allocator>::find (int k) {
  if (Lazy && m_entries == nullptr) m_entries = Allocator<int>::data (4); m_entries[k & 3] += k; return m_entries[k & 3]; }
struct desc {};
int main () { htab<desc> h; htab<desc, true> l; printf ("%d %d %d %d\n", h.find (5), h.find (1), l.find (2), warm != nullptr); return 0; }
