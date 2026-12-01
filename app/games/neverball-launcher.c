/* ThinkSmart Home fixed Neverball launcher, MIT. */
#include <SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void button(FILE *file, SDL_GameController *pad, const char *name,
                   SDL_GameControllerButton button, int fallback) {
    SDL_GameControllerButtonBind binding = {0};
    if (pad) binding = SDL_GameControllerGetBindForButton(pad, button);
    fprintf(file, "%s %d\n", name, binding.bindType == SDL_CONTROLLER_BINDTYPE_BUTTON ? binding.value.button : fallback);
}
static void axis(FILE *file, SDL_GameController *pad, const char *name,
                 SDL_GameControllerAxis axis, int fallback) {
    SDL_GameControllerButtonBind binding = {0};
    if (pad) binding = SDL_GameControllerGetBindForAxis(pad, axis);
    fprintf(file, "%s %d\n", name, binding.bindType == SDL_CONTROLLER_BINDTYPE_AXIS ? binding.value.axis : fallback);
}
int main(void) {
    char base[PATH_MAX], engine[PATH_MAX], data[PATH_MAX], profile[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", base, sizeof(base)-1);
    if (n < 0 || n >= (ssize_t)sizeof(base)-1 || !getcwd(profile, sizeof(profile))) return 1;
    base[n] = 0;
    char *slash = strrchr(base, '/');
    if (!slash) return 1;
    *slash = 0;
    if (snprintf(engine, sizeof(engine), "%s/engine", base) >= (int)sizeof(engine) ||
        snprintf(data, sizeof(data), "%s/data", base) >= (int)sizeof(data)) return 1;
    /* USERDIR=. in this build keeps settings, scores and replays in its game profile. */
    if (setenv("HOME", profile, 1)) return 1;
    int fd = open("neverballrc", O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd >= 0) {
        FILE *file = fdopen(fd, "w");
        if (!file) { close(fd); unlink("neverballrc"); return 1; }
        SDL_GameController *pad = NULL;
        int device = 0;
        if (SDL_Init(SDL_INIT_GAMECONTROLLER) == 0) {
            const char *db = getenv("SDL_GAMECONTROLLERCONFIG_FILE");
            if (db) SDL_GameControllerAddMappingsFromFile(db);
            for (int i = 0; i < SDL_NumJoysticks() && !pad; ++i)
                if (SDL_IsGameController(i)) { pad = SDL_GameControllerOpen(i); device = i; }
        }
        fputs("fullscreen 1\nwidth 1280\nheight 800\nvsync 1\naniso 0\n"
              "multisample 0\nreflection 0\njoystick 1\n"
              "view_fov 50\nview_dp 95\nview_dc 25\nview_dz 250\n", file);
        fprintf(file, "joystick_device %d\n", device);
        axis(file, pad, "joystick_axis_x0", SDL_CONTROLLER_AXIS_LEFTX, 0);
        axis(file, pad, "joystick_axis_y0", SDL_CONTROLLER_AXIS_LEFTY, 1);
        axis(file, pad, "joystick_axis_x1", SDL_CONTROLLER_AXIS_RIGHTX, 2);
        axis(file, pad, "joystick_axis_y1", SDL_CONTROLLER_AXIS_RIGHTY, 3);
        button(file, pad, "joystick_button_a", SDL_CONTROLLER_BUTTON_A, 0);
        button(file, pad, "joystick_button_b", SDL_CONTROLLER_BUTTON_B, 1);
        button(file, pad, "joystick_button_x", SDL_CONTROLLER_BUTTON_X, 2);
        button(file, pad, "joystick_button_y", SDL_CONTROLLER_BUTTON_Y, 3);
        button(file, pad, "joystick_button_l1", SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 4);
        button(file, pad, "joystick_button_r1", SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 5);
        button(file, pad, "joystick_button_start", SDL_CONTROLLER_BUTTON_START, 7);
        button(file, pad, "joystick_dpad_l", SDL_CONTROLLER_BUTTON_DPAD_LEFT, -1);
        button(file, pad, "joystick_dpad_r", SDL_CONTROLLER_BUTTON_DPAD_RIGHT, -1);
        button(file, pad, "joystick_dpad_u", SDL_CONTROLLER_BUTTON_DPAD_UP, -1);
        button(file, pad, "joystick_dpad_d", SDL_CONTROLLER_BUTTON_DPAD_DOWN, -1);
        if (pad) SDL_GameControllerClose(pad);
        SDL_Quit();
        int failed = ferror(file);
        if (fclose(file) || failed) { unlink("neverballrc"); return 1; }
    } else if (errno != EEXIST) return 1;
    execl(engine, "neverball", "--data", data, (char *)NULL);
    perror("Could not start Neverball");
    return 1;
}
