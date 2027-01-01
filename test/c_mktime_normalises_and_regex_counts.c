#include <regex.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
int main(void){ const char*p[]={"a{,2}b","a{,}b","a{2,}b","a{}b","a{,2","a{x}","a{1","a{2,1}","a{1,2}{2}","a{0}b",0}; for(int f=0;f<2;f++)for(int i=0;p[i];i++){regex_t r;regmatch_t m;int e=regcomp(&r,p[i],f?REG_EXTENDED:0);if(e){printf("%s e%d\n",p[i],e);continue;}e=regexec(&r,"aaab a{,2}b a{x}",1,&m,0);printf("%s %d %d-%d\n",p[i],e,e?0:(int)m.rm_so,e?0:(int)m.rm_eo);regfree(&r);}
 setenv("TZ","UTC0",1); int v[][6]={{2002,2,-3,0,0,0},{2000,0,-400,0,0,0},{2024,1,30,25,61,61},{1999,-5,0,-1,-1,-1},{2000,26,32,0,0,-100000},{1969,11,31,23,59,58},{1900,0,1,0,0,0},{2100,1,29,0,0,0},{2024,0,1000,500,0,0}}; for(int i=0;i<9;i++){struct tm t={0};t.tm_year=v[i][0]-1900;t.tm_mon=v[i][1];t.tm_mday=v[i][2];t.tm_hour=v[i][3];t.tm_min=v[i][4];t.tm_sec=v[i][5];struct tm u=t;time_t a=mktime(&t),b=timegm(&u);printf("%lld %lld %d-%d-%d %d:%d:%d %d %d\n",(long long)a,(long long)b,t.tm_year,t.tm_mon,t.tm_mday,t.tm_hour,t.tm_min,t.tm_sec,t.tm_wday,t.tm_yday);} return 0;}
