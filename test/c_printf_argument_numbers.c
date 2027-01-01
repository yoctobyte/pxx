#include <stdio.h>
#include <math.h>
#include <errno.h>
int main(void){ int n=0; char b[9]; printf("%2$s %1$d\n",5,"pos"); printf("%1$s-%1$s-%2$5.2f|%3$-6ld|%4$lld|%5$c\n","a",3.14159,77L,-5LL,'z'); printf("%2$*1$d|%2$-*1$d|%3$.*1$f|%4$0*1$x\n",6,42,2.0,255); printf("%3$zu %1$Lg %2$p 100%%\n",1.5L,(void*)16,(size_t)9); printf("%1$d%2$n\n",12345,&n); printf("%d %d\n",n,snprintf(b,9,"%2$s%1$s","world","hello")); puts(b); printf("%2$d %1$.*3$s\n","abcdef",1,2); printf("%F %f %F %E %G\n",-INFINITY,INFINITY,NAN,INFINITY,-INFINITY); errno=2; printf("%2$d %m %1$d\n",1,2); return 0; }
