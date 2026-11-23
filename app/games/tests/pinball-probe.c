/* Optional native SDL render/input probe, MIT. Never installed on the device. */
#define _GNU_SOURCE
#include <SDL.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
static SDL_Joystick *pad;
static void size(int *w,int *h) {
    if(getenv("THINKSMART_PINBALL_PROBE")&&!getenv("THINKSMART_PINBALL_NATIVE_SIZE")) {
        const int portrait=getenv("THINKSMART_PINBALL_PORTRAIT")!=NULL;
        *w=portrait?800:1280;*h=portrait?1280:800;
    }
}
SDL_Window *SDL_CreateWindow(const char *name,int x,int y,int w,int h,Uint32 flags) {
    SDL_Window *(*real)(const char*,int,int,int,int,Uint32)=dlsym(RTLD_NEXT,"SDL_CreateWindow");
    size(&w,&h);SDL_Window *window=real(name,x,y,w,h,flags);
    if(getenv("THINKSMART_PINBALL_PROBE")) {
        int id=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,16,1);
        if(id>=0)pad=SDL_JoystickOpen(id);
        if(pad) {
            SDL_JoystickSetVirtualAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT,SDL_JOYSTICK_AXIS_MIN);
            SDL_JoystickSetVirtualAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,SDL_JOYSTICK_AXIS_MIN);
        }
    }
    return window;
}
void SDL_SetWindowSize(SDL_Window *window,int w,int h) {
    void (*real)(SDL_Window*,int,int)=dlsym(RTLD_NEXT,"SDL_SetWindowSize");
    size(&w,&h);real(window,w,h);
}
int SDL_SetWindowFullscreen(SDL_Window *window,Uint32 flags) {
    int (*real)(SDL_Window*,Uint32)=dlsym(RTLD_NEXT,"SDL_SetWindowFullscreen");
    return getenv("THINKSMART_PINBALL_PROBE")&&!getenv("THINKSMART_PINBALL_NATIVE_SIZE")?0:real(window,flags);
}
void SDL_RenderPresent(SDL_Renderer *renderer) {
    void (*real)(SDL_Renderer*)=dlsym(RTLD_NEXT,"SDL_RenderPresent");
    static int frame;
    const char *directory=getenv("THINKSMART_PINBALL_PROBE");
    if(directory) {
        ++frame;
        if(pad) {
            SDL_JoystickSetVirtualButton(pad,SDL_CONTROLLER_BUTTON_X,frame>=180&&frame<190);
            SDL_JoystickSetVirtualButton(pad,SDL_CONTROLLER_BUTTON_A,frame>=300&&frame<360);
            SDL_JoystickSetVirtualButton(pad,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,frame>=380&&frame<400);
            SDL_JoystickSetVirtualButton(pad,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,frame>=400&&frame<420);
            SDL_JoystickSetVirtualAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT,frame>=380&&frame<430?SDL_JOYSTICK_AXIS_MAX:SDL_JOYSTICK_AXIS_MIN);
            SDL_JoystickSetVirtualAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,frame>=400&&frame<450?SDL_JOYSTICK_AXIS_MAX:SDL_JOYSTICK_AXIS_MIN);
        }
        if(frame==30||frame==330||frame==425||frame==480) {
            int w,h;SDL_GetRendererOutputSize(renderer,&w,&h);
            SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_RGBA32);
            if(surface) {
                if(!SDL_RenderReadPixels(renderer,NULL,SDL_PIXELFORMAT_RGBA32,surface->pixels,surface->pitch)) {
                    char name[4096];snprintf(name,sizeof(name),"%s/frame-%d.bmp",directory,frame);SDL_SaveBMP(surface,name);
                    fprintf(stderr,"Pinball captured frame %d at %dx%d\n",frame,w,h);
                }
                SDL_FreeSurface(surface);
            }
        }
        if(frame==540) {SDL_Event event={0};event.type=SDL_QUIT;SDL_PushEvent(&event);}
    }
    real(renderer);
}
