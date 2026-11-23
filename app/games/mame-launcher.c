/* ThinkSmart Home curated arcade launcher, MIT. */
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#ifndef THINKSMART_MAME_SYSTEM
#error A curated MAME system must be selected at build time
#endif
int main(void){
 char base[PATH_MAX],engine[PATH_MAX],core[PATH_MAX],rom[PATH_MAX];ssize_t n=readlink("/proc/self/exe",base,sizeof(base)-1);if(n<0||n>=(ssize_t)sizeof(base)-1)return 1;base[n]=0;
 char *slash=strrchr(base,'/');if(!slash)return 1;*slash=0;
 if(snprintf(rom,sizeof(rom),"%s/roms/%s.zip",base,THINKSMART_MAME_SYSTEM)>=(int)sizeof(rom))return 1;
 slash=strrchr(base,'/');if(!slash)return 1;*slash=0;
 if(snprintf(engine,sizeof(engine),"%s/mame/engine",base)>=(int)sizeof(engine)||snprintf(core,sizeof(core),"%s/mame/core.so",base)>=(int)sizeof(core))return 1;
 execl(engine,"arcade-player",core,rom,(char*)NULL);perror("Could not start arcade player");return 1;
}
