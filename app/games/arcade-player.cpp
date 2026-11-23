// ThinkSmart Home minimal software-core player. Original code MIT.
#include "../third_party/libretro/libretro.h"
#include <SDL.h>
#include <dlfcn.h>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits.h>
#include <string>
#include <map>
#include <unistd.h>

static volatile std::sig_atomic_t quitting;
static void exitSignal(int){quitting=1;}
static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static SDL_GameController *pad;
static SDL_AudioDeviceID audio;
static unsigned rotation, pixel=RETRO_PIXEL_FORMAT_0RGB1555, width, height;
static bool headless, paused, manualPause;
static unsigned frame, testFrames;
static double fps=60, sampleRate=48000;
static float aspect=4.0f/3;
static std::string profile;
static std::map<std::string,std::string> options;
static void logMessage(enum retro_log_level level,const char *format,...){if(level<RETRO_LOG_WARN)return;va_list ap;va_start(ap,format);vfprintf(stderr,format,ap);va_end(ap);}
static bool environment(unsigned cmd,void *data){
    switch(cmd){
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:static_cast<retro_log_callback*>(data)->log=logMessage;return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *static_cast<const char**>(data)=profile.c_str();return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:{unsigned value=*static_cast<unsigned*>(data);if(value>RETRO_PIXEL_FORMAT_RGB565)return false;pixel=value;return true;}
    case RETRO_ENVIRONMENT_SET_ROTATION:rotation=*static_cast<unsigned*>(data)%4;return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:*static_cast<bool*>(data)=true;return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:*static_cast<unsigned*>(data)=0;return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES:{
        const auto *v=static_cast<retro_variable*>(data);
        for(;v->key;v++)if(v->value){const char *p=strchr(v->value,';');if(p){while(*++p==' ');options[v->key]=std::string(p,strcspn(p,"|"));}}
        return true;}
    case RETRO_ENVIRONMENT_GET_VARIABLE:{
        auto *v=static_cast<retro_variable*>(data);
        if(!strcmp(v->key,"mame2003-plus_cpu_clock_scale")){v->value="100";return true;}
        if(!strcmp(v->key,"mame2003-plus_sample_rate")){v->value="48000";return true;}
        if(!strcmp(v->key,"mame2003-plus_input_interface")){v->value="retropad";return true;}
        auto i=options.find(v->key);
        if(i==options.end()){v->value=nullptr;return false;}v->value=i->second.c_str();return true;}
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:*static_cast<bool*>(data)=false;return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:return true;
    case RETRO_ENVIRONMENT_GET_INPUT_MAX_USERS:*static_cast<unsigned*>(data)=1;return true;
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:return true;
    case RETRO_ENVIRONMENT_SHUTDOWN:quitting=1;return true;
    default:return false;
    }
}
static void draw(){
    if(!texture||!renderer)return;
    int w,h;SDL_GetRendererOutputSize(renderer,&w,&h);
    double ratio=aspect>0?aspect:double(width)/height;if(rotation%2)ratio=1/ratio;
    int dw=w,dh=int(w/ratio);if(dh>h){dh=h;dw=int(h*ratio);}
    SDL_Rect dest={(w-dw)/2,(h-dh)/2,dw,dh};
    if(rotation%2){dest.x=(w-dh)/2;dest.y=(h-dw)/2;dest.w=dh;dest.h=dw;}
    SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);
    SDL_RenderCopyEx(renderer,texture,nullptr,&dest,-90.0*rotation,nullptr,SDL_FLIP_NONE);
    if(paused){SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);SDL_SetRenderDrawColor(renderer,0,0,0,150);SDL_RenderFillRect(renderer,nullptr);SDL_SetRenderDrawColor(renderer,255,255,255,220);SDL_Rect a={w/2-24,h/2-30,16,60},b={w/2+8,h/2-30,16,60};SDL_RenderFillRect(renderer,&a);SDL_RenderFillRect(renderer,&b);}
    if(const char *directory=getenv("THINKSMART_GAME_PROBE_DIR"))if(frame==300||frame==900||frame==1500){
        auto *image=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_RGBA32);
        if(image){if(!SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_RGBA32,image->pixels,image->pitch)){char name[PATH_MAX];snprintf(name,sizeof(name),"%s/frame-%u.bmp",directory,frame);SDL_SaveBMP(image,name);}SDL_FreeSurface(image);}
    }
    SDL_RenderPresent(renderer);
}
static void video(const void *data,unsigned w,unsigned h,size_t pitch){
    if(headless||!renderer||!w||!h||w>2048||h>2048)return;
    if(data&&data!=RETRO_HW_FRAME_BUFFER_VALID){
        if(!texture||w!=width||h!=height){if(texture)SDL_DestroyTexture(texture);width=w;height=h;auto format=pixel==RETRO_PIXEL_FORMAT_XRGB8888?SDL_PIXELFORMAT_ARGB8888:pixel==RETRO_PIXEL_FORMAT_RGB565?SDL_PIXELFORMAT_RGB565:SDL_PIXELFORMAT_RGB555;texture=SDL_CreateTexture(renderer,format,SDL_TEXTUREACCESS_STREAMING,w,h);if(!texture){quitting=1;return;}SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE);}
        SDL_UpdateTexture(texture,nullptr,data,int(pitch));
    }
    draw();
}
static size_t samples(const int16_t *data,size_t frames){
    if(audio&&!paused){if(SDL_GetQueuedAudioSize(audio)>sampleRate*4*0.25)SDL_ClearQueuedAudio(audio);SDL_QueueAudio(audio,data,Uint32(frames*4));}return frames;
}
static void sample(int16_t l,int16_t r){int16_t pair[2]={l,r};samples(pair,1);}
static void pollInput(){
    SDL_Event e;while(SDL_PollEvent(&e)){if(e.type==SDL_QUIT)quitting=1;if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE)quitting=1;}
    if(pad&&!SDL_GameControllerGetAttached(pad)){SDL_GameControllerClose(pad);pad=nullptr;if(audio)SDL_ClearQueuedAudio(audio);}
    if(!pad)for(int i=0;i<SDL_NumJoysticks();i++)if(SDL_IsGameController(i)&&(pad=SDL_GameControllerOpen(i)))break;
    static bool wasY;bool y=pad&&SDL_GameControllerGetButton(pad,SDL_CONTROLLER_BUTTON_Y);if(y&&!wasY){manualPause=!manualPause;if(audio)SDL_ClearQueuedAudio(audio);}wasY=y;
    paused=!headless&&(manualPause||(!pad&&!testFrames));
}
static int16_t input(unsigned port,unsigned device,unsigned,unsigned id){
    if(port||device!=RETRO_DEVICE_JOYPAD)return 0;
    uint16_t mask=0;
    if(testFrames){if(frame>=600&&frame<610)mask|=1<<RETRO_DEVICE_ID_JOYPAD_SELECT;if((frame>=660&&frame<670)||(frame>=1200&&frame<1210))mask|=1<<RETRO_DEVICE_ID_JOYPAD_START;if(frame>720)mask|=1<<RETRO_DEVICE_ID_JOYPAD_B;if(frame>=1380&&frame<1440)mask|=1<<RETRO_DEVICE_ID_JOYPAD_LEFT;}
    else if(pad&&!paused){
        // Stick clicks are reserved by the core for menus, not gameplay.
        const SDL_GameControllerButton buttons[16]={SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_X,SDL_CONTROLLER_BUTTON_BACK,SDL_CONTROLLER_BUTTON_START,SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_INVALID,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,SDL_CONTROLLER_BUTTON_INVALID,SDL_CONTROLLER_BUTTON_INVALID,SDL_CONTROLLER_BUTTON_INVALID,SDL_CONTROLLER_BUTTON_INVALID};
        for(unsigned n=0;n<16;n++)if(buttons[n]!=SDL_CONTROLLER_BUTTON_INVALID&&SDL_GameControllerGetButton(pad,buttons[n]))mask|=1<<n;
        const int x=SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTX),y=SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTY);
        if(x<-10000)mask|=1<<RETRO_DEVICE_ID_JOYPAD_LEFT;if(x>10000)mask|=1<<RETRO_DEVICE_ID_JOYPAD_RIGHT;if(y<-10000)mask|=1<<RETRO_DEVICE_ID_JOYPAD_UP;if(y>10000)mask|=1<<RETRO_DEVICE_ID_JOYPAD_DOWN;
    }
    return id==RETRO_DEVICE_ID_JOYPAD_MASK?int16_t(mask):id<16?bool(mask&(1<<id)):0;
}
int main(int argc,char **argv){
    if(argc!=3&&argc!=5){fprintf(stderr,"Usage: arcade-player CORE ROM [--bench-frames N]\n");return 1;}
    if(argc==5){if(strcmp(argv[3],"--bench-frames")&&strcmp(argv[3],"--render-frames"))return 1;testFrames=unsigned(atoi(argv[4]));if(!testFrames||testFrames>36000)return 1;headless=!strcmp(argv[3],"--bench-frames");}
    char path[PATH_MAX];if(!getcwd(path,sizeof(path)))return 1;profile=path;
    std::signal(SIGTERM,exitSignal);std::signal(SIGINT,exitSignal);
    if(SDL_Init(SDL_INIT_TIMER|SDL_INIT_GAMECONTROLLER|(headless?0:SDL_INIT_VIDEO))){fprintf(stderr,"SDL: %s\n",SDL_GetError());return 1;}
    if(const char *p=getenv("SDL_GAMECONTROLLERCONFIG_FILE"))SDL_GameControllerAddMappingsFromFile(p);
    void *library=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!library){fprintf(stderr,"Core: %s\n",dlerror());return 1;}
#define CORE(F) auto F=reinterpret_cast<decltype(&retro_##F)>(dlsym(library,"retro_" #F));if(!F){fprintf(stderr,"Missing core API: " #F "\n");return 1;}
    CORE(set_environment) CORE(set_video_refresh) CORE(set_audio_sample) CORE(set_audio_sample_batch) CORE(set_input_poll) CORE(set_input_state) CORE(init) CORE(deinit) CORE(load_game) CORE(unload_game) CORE(run) CORE(get_system_av_info) CORE(set_controller_port_device)
    set_environment(environment);set_video_refresh(video);set_audio_sample(sample);set_audio_sample_batch(samples);set_input_poll(pollInput);set_input_state(input);init();
    retro_game_info game={argv[2],nullptr,0,nullptr};if(!load_game(&game)){fprintf(stderr,"ROM set could not be loaded\n");deinit();return 1;}
    set_controller_port_device(0,RETRO_DEVICE_JOYPAD);
    retro_system_av_info av{};get_system_av_info(&av);fps=av.timing.fps;sampleRate=av.timing.sample_rate;aspect=av.geometry.aspect_ratio;
    if(fps<10||fps>240||sampleRate<8000||sampleRate>192000){unload_game();deinit();return 1;}
    if(!headless){
        SDL_SetHint(SDL_HINT_RENDER_DRIVER,"opengles2");
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");window=SDL_CreateWindow("ThinkSmart Arcade",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,960,720,SDL_WINDOW_FULLSCREEN_DESKTOP|SDL_WINDOW_RESIZABLE);
        if(window)renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED);
        if(!renderer){fprintf(stderr,"Renderer: %s\n",SDL_GetError());unload_game();deinit();return 1;}
        SDL_RendererInfo ri{};SDL_GetRendererInfo(renderer,&ri);fprintf(stderr,"Arcade renderer: %s\n",ri.name);SDL_ShowCursor(SDL_DISABLE);
        if(!getenv("THINKSMART_ARCADE_MUTE")){SDL_InitSubSystem(SDL_INIT_AUDIO);SDL_AudioSpec want{},got{};want.freq=int(sampleRate);want.format=AUDIO_S16SYS;want.channels=2;want.samples=1024;audio=SDL_OpenAudioDevice(nullptr,0,&want,&got,0);if(!audio)fprintf(stderr,"Audio: %s\n",SDL_GetError());else SDL_PauseAudioDevice(audio,0);}
    }
    const auto frequency=SDL_GetPerformanceFrequency();auto start=SDL_GetPerformanceCounter(),next=start;
    while(!quitting&&(!testFrames||frame<testFrames)){
        pollInput();if(paused){draw();SDL_Delay(20);next=SDL_GetPerformanceCounter();continue;}
        run();++frame;
        if(!headless){next+=Uint64(double(frequency)/fps);auto now=SDL_GetPerformanceCounter();if(next>now){double ms=double(next-now)*1000/frequency;if(ms>=1)SDL_Delay(Uint32(ms));}else if(now-next>frequency/4)next=now;}
    }
    double elapsed=double(SDL_GetPerformanceCounter()-start)/frequency;fprintf(stderr,"Arcade frames: %u in %.3fs (%.1f%% nominal)\n",frame,elapsed,frame/(elapsed*fps)*100);
    unload_game();deinit();if(audio)SDL_CloseAudioDevice(audio);if(pad)SDL_GameControllerClose(pad);if(texture)SDL_DestroyTexture(texture);if(renderer)SDL_DestroyRenderer(renderer);if(window)SDL_DestroyWindow(window);SDL_Quit();dlclose(library);return 0;
}
