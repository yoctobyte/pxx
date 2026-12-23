/* pxx --link reads ar archives: a member is linked only when it defines a
   symbol the link still needs (the chain a -> b, in either archive order),
   and the member nothing needs stays out even though it references a
   symbol no one defines. feature-a-link-archives */
#include <stdio.h>
int twice(int);
int main(void) { printf("%d\n", twice(20)); return 0; }
