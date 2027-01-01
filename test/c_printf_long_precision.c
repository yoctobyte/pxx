#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static void t(int p){ char *b=malloc(6000); char g[8]="guard"; int n=snprintf(b,6000,"%.*f|%.*e|%.*g|%.*a|%d",p,1.1,p,1.1,p,1.1,p,1.1,7); unsigned h=0; for(int i=0;i<n;i++)h=h*31+b[i]; printf("%d %u %s %s %s\n",n,h,g,b+n-12,strlen(b)==n?"ok":"bad"); free(b); }
int main(void){ t(5);t(100);t(500);t(555);t(600);t(1200); printf("%.0f %.700f\n",1e300,1e300); return 0; }
