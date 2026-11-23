// Original ThinkSmart Home controller aggregation, MIT.
#pragma once
#include <SDL.h>
#include <map>

namespace thinksmart_pinball {
class Flippers {
    struct Pad { bool shoulder[2]{},trigger[2]{}; };
    std::map<SDL_JoystickID,Pad> pads;
    bool held(int side)const {
        for(const auto &entry:pads)if(entry.second.shoulder[side]||entry.second.trigger[side])return true;
        return false;
    }
public:
    // SDL maps trigger axes to 0..32767. Hysteresis avoids resting noise/chatter.
    static constexpr int pressThreshold=6000,releaseThreshold=3000;
    template<class Send> bool handle(const SDL_Event &event,Send send,bool blocked=false) {
        const bool button=(event.type==SDL_CONTROLLERBUTTONDOWN||event.type==SDL_CONTROLLERBUTTONUP)
            &&(event.cbutton.button==SDL_CONTROLLER_BUTTON_LEFTSHOULDER||event.cbutton.button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        const bool axis=event.type==SDL_CONTROLLERAXISMOTION
            &&(event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT||event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
        const bool removed=event.type==SDL_JOYDEVICEREMOVED||event.type==SDL_CONTROLLERDEVICEREMOVED;
        const bool unfocused=event.type==SDL_WINDOWEVENT
            &&(event.window.event==SDL_WINDOWEVENT_FOCUS_LOST||event.window.event==SDL_WINDOWEVENT_HIDDEN);
        if(!blocked&&!button&&!axis&&!removed&&!unfocused)return false;
        const bool previous[2]={held(0),held(1)};
        if(blocked||unfocused)pads.clear();
        else if(removed)pads.erase(event.jdevice.which);
        else if(button)pads[event.cbutton.which].shoulder[event.cbutton.button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER]=event.type==SDL_CONTROLLERBUTTONDOWN;
        else if(axis) {
            auto &active=pads[event.caxis.which].trigger[event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT];
            active=active?event.caxis.value>releaseThreshold:event.caxis.value>=pressThreshold;
        }
        for(int side=0;side<2;side++)if(previous[side]!=held(side))send(side,held(side));
        return button||axis;
    }
};
}
