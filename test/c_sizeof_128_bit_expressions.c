/* sizeof of expressions of every width */
#include <stdio.h>
int main(void){ unsigned __int128 w=1; __int128 s=2; long l=1; float f=1; _Bool b=1; char c=1;
#define Z(e) printf("%d ", (int)sizeof(e))
Z(w|7); Z(7|w); Z(w+1); Z(w*w); Z(-w); Z(~w); Z(w<<1); Z(1<<w); Z(w>>3); Z(w==1); Z(!w); Z(w?w:1); Z(1?1:w); Z((w,1)); Z((1,w)); Z(w=1); Z(w+=1); Z(w++); Z(s-l); Z(w+f); Z(w%3); Z(w&1); Z(w^l); Z(w/2); Z(s&&w); puts("");
Z(c+c); Z(-c); Z(~b); Z(c<<l); Z(l<<c); Z(f+1); Z(f+1.0); Z(c?c:c); Z(b?1:l); Z(+c); Z(c++); Z(c=l); Z((c,c)); Z(c|l); Z(1.0f*2); Z(1.0L+1); Z('a'); Z(L'a'); Z(1u+1l); Z(1ull|1); Z(&c-&c); Z(sizeof c); puts(""); return 0; }
