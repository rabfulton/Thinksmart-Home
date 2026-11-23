// SPDX-License-Identifier: MIT
// Runs only during controller setup, active Games browsing or a game.
// No audio/video initialisation.
#include <SDL.h>
#include <cstdio>
#include <string>

static std::string quote(const char *s) {
    std::string out="\"";
    if(s)for(const unsigned char *p=(const unsigned char*)s;*p;++p){
        if(*p=='"'||*p=='\\'){out+='\\';out+=(char)*p;}
        else if(*p>=32)out+=(char)*p;
    }
    return out+'"';
}
int main(){
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI,"0");
    if(SDL_Init(SDL_INIT_GAMECONTROLLER|SDL_INIT_JOYSTICK|SDL_INIT_EVENTS)<0)return 1;
    SDL_GameController *controller=nullptr;SDL_Joystick *joystick=nullptr;
    Uint32 last=0,held=0;std::string previous;
    for(;;){
        SDL_Event event;while(SDL_PollEvent(&event))if(event.type==SDL_QUIT){SDL_Quit();return 0;}
        if(joystick&&!SDL_JoystickGetAttached(joystick)){
            if(controller)SDL_GameControllerClose(controller);else SDL_JoystickClose(joystick);
            controller=nullptr;joystick=nullptr;held=0;
        }
        if(!joystick&&SDL_NumJoysticks()>0){
            if(SDL_IsGameController(0)){controller=SDL_GameControllerOpen(0);joystick=controller?SDL_GameControllerGetJoystick(controller):nullptr;}
            else joystick=SDL_JoystickOpen(0);
        }
        const Uint32 now=SDL_GetTicks();
        if(now-last>=50){
            last=now;std::string out="{\"connected\":"+std::string(joystick?"true":"false")+",\"mapped\":"+(controller?"true":"false");
            if(joystick){
                out+=",\"name\":"+quote(SDL_JoystickName(joystick))+",\"buttons\":[";
                int count=controller?SDL_CONTROLLER_BUTTON_MAX:SDL_JoystickNumButtons(joystick);bool comma=false;
                for(int b=0;b<count&&b<64;++b)if(controller?SDL_GameControllerGetButton(controller,(SDL_GameControllerButton)b):SDL_JoystickGetButton(joystick,b)){
                    if(comma)out+=",";comma=true;
                    out+=controller?quote(SDL_GameControllerGetStringForButton((SDL_GameControllerButton)b)):std::to_string(b);
                }
                out+="],\"axes\":[";
                count=controller?SDL_CONTROLLER_AXIS_MAX:SDL_JoystickNumAxes(joystick);
                for(int a=0;a<count&&a<16;++a){
                    if(a)out+=",";
                    int v=controller?SDL_GameControllerGetAxis(controller,(SDL_GameControllerAxis)a):SDL_JoystickGetAxis(joystick,a);
                    // Quantise to reduce updates and ignore resting stick noise.
                    out+=std::to_string(v/2048);
                }
                out+="]";
                bool exit=controller&&SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_BACK)&&SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_START);
                if(exit){if(!held)held=now;}else held=0;
                out+=",\"exit\":"+std::string(held&&now-held>=1000?"true":"false");
            }
            out+="}";
            if(out!=previous){puts(out.c_str());fflush(stdout);previous=out;}
        }
        SDL_Delay(10);
    }
}
