/* Virtual gamepad regression for the Gunroar bridge. MIT. */
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
Uint8 *thinksmart_keyboard(int twin);
int main(void) {
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) == 0);
    int index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 16, 1);
    assert(index >= 0);
    SDL_Joystick *joy = SDL_JoystickOpen(index);
    assert(joy);
    assert(!thinksmart_keyboard(0)[SDL_SCANCODE_Z]);
    SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_A, 1);
    SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_START, 1);
    SDL_JoystickSetVirtualAxis(joy, SDL_CONTROLLER_AXIS_LEFTX, 26000);
    SDL_JoystickSetVirtualAxis(joy, SDL_CONTROLLER_AXIS_RIGHTY, -27000);
    SDL_PumpEvents();
    Uint8 *keys = thinksmart_keyboard(0);
    assert(keys[SDL_SCANCODE_Z] && keys[SDL_SCANCODE_P] && keys[SDL_SCANCODE_RIGHT]);
    keys = thinksmart_keyboard(1);
    assert(keys[SDL_SCANCODE_Z] && keys[SDL_SCANCODE_D] && keys[SDL_SCANCODE_I]);
    SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_A, 0);
    SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_B, 1);
    SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_BACK, 1);
    SDL_JoystickSetVirtualAxis(joy, SDL_CONTROLLER_AXIS_LEFTX, 5000);
    SDL_PumpEvents();
    keys = thinksmart_keyboard(0);
    assert(!keys[SDL_SCANCODE_Z] && keys[SDL_SCANCODE_X] && keys[SDL_SCANCODE_ESCAPE]);
    assert(!keys[SDL_SCANCODE_RIGHT]);
    SDL_JoystickClose(joy);
    assert(SDL_JoystickDetachVirtual(index) == 0);
    SDL_PumpEvents();
    keys = thinksmart_keyboard(0);
    assert(!keys[SDL_SCANCODE_Z] && !keys[SDL_SCANCODE_X] && !keys[SDL_SCANCODE_ESCAPE]);
    index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 16, 1);
    assert(index >= 0);
    joy = SDL_JoystickOpen(index);
    SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_A, 1);
    SDL_PumpEvents();
    assert(thinksmart_keyboard(0)[SDL_SCANCODE_Z]);
    SDL_JoystickClose(joy);
    SDL_Quit();
    puts("Gunroar controller/menu/sticks/deadzone/disconnect/reconnect checks passed");
}
