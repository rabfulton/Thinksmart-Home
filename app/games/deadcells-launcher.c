/* ThinkSmart's fixed local launcher; original code, MIT. Game supplied privately. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void){
    char executable[PATH_MAX],engine[PATH_MAX],libraries[PATH_MAX];
    ssize_t length=readlink("/proc/self/exe",executable,sizeof(executable)-1);
    if(length<0||(size_t)length>=sizeof(executable)-1)return 1;
    executable[length]=0;char *slash=strrchr(executable,'/');if(!slash)return 1;*slash=0;
    if(snprintf(engine,sizeof(engine),"%s/engine",executable)>=(int)sizeof(engine)||
       snprintf(libraries,sizeof(libraries),"%s/lib",executable)>=(int)sizeof(libraries))return 1;
    struct stat data;
    if(stat("res.pak",&data)||!S_ISREG(data.st_mode)){
        fprintf(stderr,"Dead Cells: game data is missing from the writable profile\n");return 1;
    }
    if(mkdir("save",0700)&&errno!=EEXIST){perror("Dead Cells save directory");return 1;}
    if(setenv("LD_LIBRARY_PATH",libraries,1)||setenv("HL_GC_THRESHOLD","0.05",1)||
       setenv("HL_GC_MEMORY_LIMIT","268435456",1)||setenv("HL_GC_PRESSURE_THRESHOLD","0.6",1)||
       setenv("ALSOFT_DRIVERS","alsa",0))return 1;
    /* Keep the launcher's private working directory; v1.2 writes save/ beside res.pak. */
    execl(engine,engine,(char *)NULL);perror("Dead Cells engine");return 1;
}
