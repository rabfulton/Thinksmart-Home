/* ThinkSmart Home controller bridge, MIT. No virtual keyboard or input grab. */
#include <SDL.h>
#include <stdlib.h>
#include <string.h>

static SDL_GameController *pad;
static Uint8 keys[2][SDL_NUM_SCANCODES];
static void key(Uint8 *out, SDL_Scancode code, int pressed) {
    if (pressed) out[code] = SDL_PRESSED;
}

Uint8 *thinksmart_keyboard(int twin) {
    int count = 0;
    const Uint8 *keyboard = SDL_GetKeyboardState(&count);
    Uint8 *out = keys[twin != 0];
    memset(out, 0, SDL_NUM_SCANCODES);
    memcpy(out, keyboard, count < SDL_NUM_SCANCODES ? count : SDL_NUM_SCANCODES);
    if (pad && !SDL_GameControllerGetAttached(pad)) {
        SDL_GameControllerClose(pad);
        pad = NULL;
    }
    if (!pad) {
        const char *mappings = getenv("SDL_GAMECONTROLLERCONFIG_FILE");
        if (mappings) SDL_GameControllerAddMappingsFromFile(mappings);
        for (int i = 0; i < SDL_NumJoysticks(); ++i)
            if (SDL_IsGameController(i) && (pad = SDL_GameControllerOpen(i))) break;
    }
    if (!pad) return out;
    SDL_GameControllerUpdate();
    const int x = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
    const int y = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
    key(out, twin ? SDL_SCANCODE_A : SDL_SCANCODE_LEFT, x < -10000 || SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT));
    key(out, twin ? SDL_SCANCODE_D : SDL_SCANCODE_RIGHT, x > 10000 || SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    key(out, twin ? SDL_SCANCODE_W : SDL_SCANCODE_UP, y < -10000 || SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP));
    key(out, twin ? SDL_SCANCODE_S : SDL_SCANCODE_DOWN, y > 10000 || SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN));
    if (twin) {
        const int rx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX);
        const int ry = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY);
        key(out, SDL_SCANCODE_J, rx < -10000);
        key(out, SDL_SCANCODE_L, rx > 10000);
        key(out, SDL_SCANCODE_I, ry < -10000);
        key(out, SDL_SCANCODE_K, ry > 10000);
    }
    key(out, SDL_SCANCODE_Z, SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A));
    key(out, SDL_SCANCODE_X, SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B));
    key(out, SDL_SCANCODE_P, SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_START));
    key(out, SDL_SCANCODE_ESCAPE, SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_BACK));
    return out;
}
