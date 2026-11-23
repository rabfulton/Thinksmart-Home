// Original ThinkSmart Home virtual-pad/player checks, MIT.
#define main arcade_player_entry
#include "../arcade-player.cpp"
#undef main
#include <cassert>
int main(){
 SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");assert(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER));
 int index=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,16,1);assert(index>=0);auto *joy=SDL_JoystickOpen(index);assert(joy);pollInput();assert(pad&&!paused);
 SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_A,1);SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_B,1);SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_BACK,1);SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_START,1);SDL_JoystickSetVirtualAxis(joy,SDL_CONTROLLER_AXIS_LEFTX,-26000);pollInput();
 assert(input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_B));assert(input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_A));assert(input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_SELECT));assert(input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_START));assert(input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_LEFT));assert(!input(1,RETRO_DEVICE_JOYPAD,0,0));
 SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_LEFTSTICK,1);SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_RIGHTSTICK,1);pollInput();
 assert(!input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_L3));assert(!input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_R3));assert(!(uint16_t(input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_MASK))&((1<<RETRO_DEVICE_ID_JOYPAD_L3)|(1<<RETRO_DEVICE_ID_JOYPAD_R3))));assert(input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_LEFT));assert(input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_B));
 SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_Y,1);pollInput();assert(paused);pollInput();assert(paused);assert(!input(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_B));SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_Y,0);pollInput();SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_Y,1);pollInput();assert(!paused);
 SDL_JoystickClose(joy);SDL_JoystickDetachVirtual(index);pollInput();assert(paused&&!pad);index=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,16,1);assert(index>=0);pollInput();assert(pad&&!paused);
 unsigned good=RETRO_PIXEL_FORMAT_RGB565,bad=100;assert(environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT,&good));assert(!environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT,&bad));assert(pixel==good);
 retro_variable variable={"mame2003-plus_cpu_clock_scale",nullptr};assert(environment(RETRO_ENVIRONMENT_GET_VARIABLE,&variable));assert(!strcmp(variable.value,"100"));variable={"missing",nullptr};assert(!environment(RETRO_ENVIRONMENT_GET_VARIABLE,&variable));
 SDL_GameControllerClose(pad);pad=nullptr;SDL_JoystickDetachVirtual(index);SDL_Quit();puts("Arcade pad/coin/start/fire/pause/reconnect/pixel-format checks passed");
}
