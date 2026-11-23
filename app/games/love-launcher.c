/* ThinkSmart Home, MIT. Run the system LÖVE engine with the packaged game. */
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main(void) {
    char path[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", path, sizeof(path)-1);
    if (n < 0 || n >= (ssize_t)sizeof(path)-1) return 1;
    path[n] = '\0';
    char *slash = strrchr(path, '/');
    if (!slash || (size_t)(slash-path)+sizeof("/ascent.love") > sizeof(path)) return 1;
    strcpy(slash, "/ascent.love");
    execl("/usr/bin/love", "love", path, (char *)NULL);
    perror("Could not start LÖVE");
    return 1;
}
