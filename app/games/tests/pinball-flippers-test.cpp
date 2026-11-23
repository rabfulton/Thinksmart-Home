// Original ThinkSmart Home input regression, MIT. No game data required.
#include "../pinball-flippers.h"
#include <cassert>
#include <cstdio>
#include <utility>
#include <vector>
int main() {
    thinksmart_pinball::Flippers input;std::vector<std::pair<int,bool>> changes;
    auto send=[&](int side,bool down){changes.emplace_back(side,down);};
    auto shoulder=[&](int side,bool down,int id=1){SDL_Event e{};e.type=down?SDL_CONTROLLERBUTTONDOWN:SDL_CONTROLLERBUTTONUP;e.cbutton.which=id;e.cbutton.button=side?SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:SDL_CONTROLLER_BUTTON_LEFTSHOULDER;assert(input.handle(e,send));};
    auto trigger=[&](int side,int value,int id=1){SDL_Event e{};e.type=SDL_CONTROLLERAXISMOTION;e.caxis.which=id;e.caxis.axis=side?SDL_CONTROLLER_AXIS_TRIGGERRIGHT:SDL_CONTROLLER_AXIS_TRIGGERLEFT;e.caxis.value=value;assert(input.handle(e,send));};
    shoulder(0,true);trigger(0,24000);shoulder(0,false);assert(changes.size()==1&&changes.back()==std::make_pair(0,true));trigger(0,0);assert(changes.back()==std::make_pair(0,false));
    changes.clear();trigger(1,25000);shoulder(1,true);trigger(1,0);assert(changes.size()==1);shoulder(1,false);assert(changes.size()==2&&changes.back()==std::make_pair(1,false));
    changes.clear();trigger(0,5500);assert(changes.empty());trigger(0,6000);trigger(0,4200);trigger(0,3100);assert(changes.size()==1);trigger(0,3000);trigger(0,-32768);assert(changes.size()==2);
    changes.clear();shoulder(0,true,1);trigger(0,22000,2);shoulder(1,true,1);SDL_Event removed{};removed.type=SDL_CONTROLLERDEVICEREMOVED;removed.cdevice.which=1;input.handle(removed,send);assert(changes.size()==3&&changes.back()==std::make_pair(1,false));removed.cdevice.which=2;input.handle(removed,send);assert(changes.back()==std::make_pair(0,false));
    changes.clear();trigger(0,25000);shoulder(1,true);SDL_Event lost{};lost.type=SDL_WINDOWEVENT;lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;input.handle(lost,send);assert(changes.size()==4&&!changes[2].second&&!changes[3].second);
    changes.clear();SDL_Event e{};e.type=SDL_CONTROLLERAXISMOTION;e.caxis.which=1;e.caxis.axis=SDL_CONTROLLER_AXIS_TRIGGERLEFT;e.caxis.value=30000;input.handle(e,send,true);assert(changes.empty());input.handle(e,send);assert(changes.size()==1);input.handle(e,send,true);assert(changes.size()==2&&!changes.back().second);
    e.type=SDL_CONTROLLERBUTTONDOWN;e.cbutton.button=SDL_CONTROLLER_BUTTON_A;assert(!input.handle(e,send));
    puts("Pinball triggers/shoulders, overlap, hysteresis, disconnect and focus checks passed");
}
