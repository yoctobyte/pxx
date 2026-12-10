// declarations for header_field_specialization_member_call.cpp
template <typename K> struct dtraits { typedef K key_type; };
template <typename K> struct dtraits<K *> { typedef K *key_type; static bool ptr () { return true; } };
template <typename H, typename V> struct mtraits { typedef typename H::key_type key_type; };
template <typename K, typename V, typename T = mtraits<dtraits<K>, V> > struct hmap;
template <typename K, typename V, typename T> struct hmap { typedef typename T::key_type key_type; key_type k[4]; V v[4]; int n;
  V *get (const key_type &key) { for (int i = 0; i < n; i++) if (k[i] == key) return &v[i]; return 0; }
  void put (const key_type &key, const V &val) { k[n] = key; v[n] = val; n++; } };
typedef union node *tree;
struct gdf { int x; hmap<tree, tree> *decls; };
struct fn { gdf *df; };
inline gdf *make_gdf () { static hmap<tree, tree> m; static gdf g = { 1, &m }; return &g; }
