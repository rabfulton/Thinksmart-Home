/* ThinkSmart Home fixed Wipeout XL launcher, MIT. */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int join(char *out, const char *base, const char *name) {
    return snprintf(out, PATH_MAX, "%s/%s", base, name) < PATH_MAX;
}
static int directory(const char *path) {
    return mkdir(path, 0700) == 0 || errno == EEXIST;
}
int main(void) {
    char base[PATH_MAX], engine[PATH_MAX], disc[PATH_MAX], music[PATH_MAX];
    char profile[PATH_MAX], prefs[PATH_MAX], ini[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", base, sizeof(base)-1);
    if (n < 0 || n >= (ssize_t)sizeof(base)-1) return 1;
    base[n] = 0;
    char *slash = strrchr(base, '/');
    if (!slash || !getcwd(profile, sizeof(profile))) return 1;
    *slash = 0;
    if (!join(engine, base, "engine") || !join(disc, base, "data/game.cue") ||
        !join(music, base, "data/music") || access(disc, R_OK)) return 1;
    /* SDL's preferences and memory cards stay in the dashboard's game profile. */
    if (!join(prefs, profile, "Psygnosis") || !directory(prefs) ||
        !join(ini, prefs, "WipeoutXL") || !directory(ini) ||
        !join(prefs, ini, "wipeoutxl.ini")) return 1;
    int fd = open(prefs, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd >= 0) {
        const char defaults[] = "widescreen = 1\nrender_scale = 1\nframe_rate = 2\nframe_cap = 30\n"
            "far_view = 0\nhd_textures = 0\nrecord_frames = 0\nrecord_replays = 0\n"
            "check_updates = 0\nskip_intro = 1\n";
        ssize_t written = write(fd, defaults, sizeof(defaults)-1);
        int closed = close(fd);
        if (written != sizeof(defaults)-1 || closed) { unlink(prefs); return 1; }
    } else if (errno != EEXIST) return 1;
    if (setenv("XDG_DATA_HOME", profile, 1) || setenv("WIPEOUT_MUSIC", music, 1)) return 1;
    execl(engine, "wipeoutxl", "--disc", disc, "--save-dir", profile,
          "--fullscreen", (char *)NULL);
    perror("Could not start Wipeout XL");
    return 1;
}
