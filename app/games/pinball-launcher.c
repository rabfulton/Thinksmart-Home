/* ThinkSmart Home fixed Space Cadet launcher, MIT. */
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main(void) {
    char base[PATH_MAX],engine[PATH_MAX],data[PATH_MAX];
    ssize_t n=readlink("/proc/self/exe",base,sizeof(base)-1);
    if(n<0||n>=(ssize_t)sizeof(base)-1)return 1;base[n]=0;
    char *slash=strrchr(base,'/');if(!slash)return 1;*slash=0;
    if(snprintf(engine,sizeof(engine),"%s/engine",base)>=(int)sizeof(engine))return 1;
    if(snprintf(data,sizeof(data),"%s/CADET.DAT",base)>=(int)sizeof(data))return 1;
    const char *table=access(data,R_OK)==0?"-table=cadet":"-table=3dpb";
    execl(engine,"SpaceCadetPinball",table,"-fullscreen",(char*)NULL);
    perror("Could not start Space Cadet Pinball");return 1;
}
