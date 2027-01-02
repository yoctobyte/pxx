#include <string>
#include <iostream>
#include <limits>
template<class T> bool ck(T a, T b, T &r) { return __builtin_mul_overflow(a, b, &r); }
int main(){ std::string s="abc"; try{s.at(9);}catch(std::exception&e){std::cout<<"ok "<<__DBL_MAX__<<"\n";}
 int r; std::cout<<__builtin_add_overflow(2147483647,1,&r)<<r<<"\n"; long l; std::cout<<ck(1L<<62,2L,l)<<l<<"\n";
 __int128 q; std::cout<<ck((__int128)1<<126,(__int128)2,q)<<(long)(q>>64)<<"\n"; unsigned char c; std::cout<<__builtin_sub_overflow(1,2,&c)<<(int)c<<"\n";
 const char*d=__DATE__; std::cout<<sizeof(__DATE__)<<d[3]<<"\n"<<std::numeric_limits<long double>::max()<<"\n"; signed char sc=-5; __int128 w=(char)sc; std::cout<<(long)w<<"\n"; }
constexpr bool cx(long a, long b) { long r = 0; return __builtin_mul_overflow(a, b, &r); }
static_assert(cx(1L<<62, 2) && !cx(3, 4));
constexpr long cv(int a) { int r = 0; if (__builtin_add_overflow(a, 1, &r)) return -1; return r; }
static_assert(cv(2147483647) == -1 && cv(4) == 5);
