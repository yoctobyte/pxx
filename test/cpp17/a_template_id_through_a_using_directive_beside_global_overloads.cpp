// unwrap<FunctionType> (r) where the global namespace has plain unwrap
// overloads and `using namespace l` brings l's unwrap templates:
// unqualified lookup takes both, so it is a template-id. Only the global
// overloads were looked at, and it was parsed as a comparison (llvm
// Core.cpp: "node kind 76").
#include <cstdio>
typedef struct OpaqueT *TRef; typedef struct OpaqueB *BRef;
namespace l {
struct Type { int k; }; struct FunctionType : Type {};
inline Type *unwrap(TRef P) { return reinterpret_cast<Type *>(P); }
template <typename T> inline T *unwrap(TRef P) { return static_cast<T *>(unwrap(P)); }
}
using namespace l;
inline int *unwrap(BRef *P) { return reinterpret_cast<int *>(P); }
int get(TRef r) { return unwrap<FunctionType>(r)->k; }
int lt(int unwrapv) { int a = 3, b = 5; return a < b; }
int main() { FunctionType f; f.k = 9; TRef r = reinterpret_cast<TRef>(static_cast<Type *>(&f)); std::printf("%d %d %d\n", get(r), unwrap(r)->k, lt(0)); }
