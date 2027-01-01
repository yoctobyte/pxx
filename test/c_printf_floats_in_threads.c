#include <stdio.h>
#include <string.h>
#include <pthread.h>
static void *w(void *a){ long id=(long)a, bad=0; char x[64], y[64]; double d=id==1?1.0/3:2.0/7e10; snprintf(x,64,"%.17g %.9f",d,d); for(int i=0;i<40000;i++){ snprintf(y,64,"%.17g %.9f",d,d); if(strcmp(x,y)) bad++; } return (void*)bad; }
int main(void){ pthread_t a,b; void *r,*s; pthread_create(&a,0,w,(void*)1); pthread_create(&b,0,w,(void*)2); pthread_join(a,&r); pthread_join(b,&s); printf("%s\n", r||s?"mixed":"clean"); return 0; }
