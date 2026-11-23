/* Optional LD_PRELOAD render probe for local game checks. MIT. */
#define _GNU_SOURCE
#include <SDL.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static SDL_Joystick *virtual_pad;
static void make_pad(void) {
    if (virtual_pad) return;
    int id = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 16, 1);
    if (id >= 0) virtual_pad = SDL_JoystickOpen(id);
}
int SDL_InitSubSystem(Uint32 flags) {
    static int (*init)(Uint32);
    static int adding;
    if (!init) init = dlsym(RTLD_NEXT,"SDL_InitSubSystem");
    int result = init(flags);
    if (!result && !adding && getenv("THINKSMART_GAME_PROBE_ARCADE") && (flags & SDL_INIT_JOYSTICK)) {
        adding = 1;
        make_pad();
        adding = 0;
    }
    return result;
}
void SDL_GL_SwapWindow(SDL_Window *window) {
    static void (*swap)(SDL_Window *);
    static int frame;
    static Uint32 start;
    if (!swap) swap = dlsym(RTLD_NEXT, "SDL_GL_SwapWindow");
    const char *directory = getenv("THINKSMART_GAME_PROBE_DIR");
    if (directory) {
        if (!frame) {
            start = SDL_GetTicks();
            SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
            make_pad();
            const unsigned char *(*getString)(unsigned) = SDL_GL_GetProcAddress("glGetString");
            fprintf(stderr, "Probe renderer: %s\n", getString(0x1f01));
        }
        ++frame;
        if (virtual_pad) {
            SDL_JoystickSetVirtualButton(virtual_pad, SDL_CONTROLLER_BUTTON_A, frame >= 90 && frame < 150);
            SDL_JoystickSetVirtualAxis(virtual_pad, SDL_CONTROLLER_AXIS_LEFTX, frame >= 160 && frame < 200 ? 26000 : 0);
            SDL_JoystickSetVirtualAxis(virtual_pad, SDL_CONTROLLER_AXIS_RIGHTY, frame >= 160 && frame < 200 ? -26000 : 0);
            if (getenv("THINKSMART_GAME_PROBE_ARCADE")) {
                SDL_JoystickSetVirtualButton(virtual_pad, SDL_CONTROLLER_BUTTON_A, frame > 250);
                SDL_JoystickSetVirtualButton(virtual_pad, SDL_CONTROLLER_BUTTON_BACK, (frame>=180 && frame<190) || (frame>=210 && frame<220));
                SDL_JoystickSetVirtualButton(virtual_pad, SDL_CONTROLLER_BUTTON_START, frame>=240 && frame<250);
                SDL_JoystickSetVirtualAxis(virtual_pad, SDL_CONTROLLER_AXIS_LEFTX, frame>=360 && frame<400 ? 22000 : 0);
                if (getenv("THINKSMART_GAME_PROBE_LATE_INPUT")) {
                    SDL_JoystickSetVirtualButton(virtual_pad, SDL_CONTROLLER_BUTTON_BACK, (frame>=900 && frame<910) || (frame>=930 && frame<940));
                    SDL_JoystickSetVirtualButton(virtual_pad, SDL_CONTROLLER_BUTTON_START, frame>=1000 && frame<1010);
                    SDL_JoystickSetVirtualButton(virtual_pad, SDL_CONTROLLER_BUTTON_A, frame>=1050);
                }
            }
        }
        if (frame == 30 || frame == 240 || (frame == 540 && getenv("THINKSMART_GAME_PROBE_ARCADE")) || (frame == 1500 && getenv("THINKSMART_GAME_PROBE_LATE_INPUT"))) {
            int w, h;
            SDL_GL_GetDrawableSize(window, &w, &h);
            int viewport[4];
            void (*getInteger)(unsigned,int*) = SDL_GL_GetProcAddress("glGetIntegerv");
            getInteger(0x0ba2,viewport);
            fprintf(stderr,"Probe drawable: %dx%d viewport: %d,%d %dx%d\n",w,h,viewport[0],viewport[1],viewport[2],viewport[3]);
            SDL_Surface *pixels = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
            if (pixels) {
                void (*readPixels)(int,int,int,int,unsigned,unsigned,void *) = SDL_GL_GetProcAddress("glReadPixels");
                readPixels(0, 0, w, h, 0x1908, 0x1401, pixels->pixels);
                void *row = malloc(pixels->pitch);
                for (int y = 0; row && y < h/2; ++y) {
                    char *a = (char *)pixels->pixels + y*pixels->pitch;
                    char *b = (char *)pixels->pixels + (h-y-1)*pixels->pitch;
                    memcpy(row,a,pixels->pitch);memcpy(a,b,pixels->pitch);memcpy(b,row,pixels->pitch);
                }
                free(row);
                char path[4096];
                snprintf(path,sizeof(path),"%s/frame-%d.bmp",directory,frame);
                SDL_SaveBMP(pixels,path);SDL_FreeSurface(pixels);
            }
        }
        if (frame == (getenv("THINKSMART_GAME_PROBE_LATE_INPUT") ? 1800 : getenv("THINKSMART_GAME_PROBE_ARCADE") ? 600 : 300)) {
            fprintf(stderr,"Probe frames: %d in %u ms\n",frame,SDL_GetTicks()-start);
            SDL_Event event = {.type = SDL_QUIT};SDL_PushEvent(&event);
        }
    }
    swap(window);
    if (directory && !getenv("THINKSMART_GAME_PROBE_ARCADE")) SDL_Delay(16);
}
