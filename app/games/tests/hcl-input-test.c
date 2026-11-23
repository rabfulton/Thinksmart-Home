// SPDX-License-Identifier: MIT
// Exercise the patched upstream input code using SDL virtual controllers.
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include "input.h"
extern void Input_InitJoystick(void);
extern void Input_CloseJoystick(void);
extern void Input_ControlButtonEvent(SDL_Event *event);
extern void Input_ControlAxisEvent(SDL_Event *event);
extern int PHL_MainLoop(void);

static int attach(void) {
    int index=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,15,1);
    assert(index>=0);
    char guid[64],mapping[768];
    SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(index),guid,sizeof guid);
    snprintf(mapping,sizeof mapping,"%s,ThinkSmart virtual controller,a:b0,b:b1,x:b2,y:b3,back:b4,guide:b5,start:b6,leftstick:b7,rightstick:b8,leftshoulder:b9,rightshoulder:b10,dpup:b11,dpdown:b12,dpleft:b13,dpright:b14,leftx:a0,lefty:a1,rightx:a2,righty:a3,lefttrigger:a4,righttrigger:a5,platform:Linux,",guid);
    assert(SDL_GameControllerAddMapping(mapping)>=0);
    return index;
}
static void press(SDL_JoystickID id,Uint8 button) {
    SDL_Event event={0};event.type=SDL_CONTROLLERBUTTONDOWN;event.cbutton.which=id;event.cbutton.state=SDL_PRESSED;event.cbutton.button=button;
    Input_ControlButtonEvent(&event);PHL_ScanInput();
}
int main(void) {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    assert(SDL_Init(SDL_INIT_GAMECONTROLLER|SDL_INIT_JOYSTICK|SDL_INIT_EVENTS)==0);
    int dummy=attach();assert(SDL_JoystickDetachVirtual(dummy)==0);SDL_PumpEvents();
    int device=attach();SDL_JoystickID id=SDL_JoystickGetDeviceInstanceID(device);assert(id>0);
    Input_InitJoystick();press(id,SDL_CONTROLLER_BUTTON_START);assert(btnStart.held);
    press(id,SDL_CONTROLLER_BUTTON_A);assert(btnFaceDown.held);
    SDL_Event event={0};event.caxis.which=id;event.caxis.axis=SDL_CONTROLLER_AXIS_LEFTX;event.caxis.value=20000;
    Input_ControlAxisEvent(&event);assert(axisX==1);
    assert(SDL_JoystickDetachVirtual(device)==0);PHL_MainLoop();PHL_ScanInput();assert(!btnStart.held&&!btnFaceDown.held&&axisX==0);
    device=attach();SDL_JoystickID next=SDL_JoystickGetDeviceInstanceID(device);assert(next>id);
    PHL_MainLoop();press(next,SDL_CONTROLLER_BUTTON_START);assert(btnStart.held);
    Input_CloseJoystick();PHL_ScanInput();assert(!btnStart.held);
    press(id,SDL_CONTROLLER_BUTTON_START);assert(!btnStart.held);
    assert(SDL_JoystickDetachVirtual(device)==0);SDL_Quit();
    puts("Hydra input passed: non-zero IDs, buttons, axes, reconnect and stale input reset");
    return 0;
}
