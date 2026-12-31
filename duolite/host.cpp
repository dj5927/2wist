// SPDX-License-Identifier: GPL-3.0-or-later
// Duo Lite host for 2wist. SDL owns only the upper DRM lease; Banana UI retains the lower display.
#include <SDL3/SDL.h>
#include <GLES3/gl3.h>
#include <libretro.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cstdarg>
#include <csignal>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <string>
#include <vector>
#include <map>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cerrno>
#include <ctime>

struct Totals { uint64_t vsyncs, flips, blits; double seconds, rate; };
extern "C" void retro_twist_speed(Totals*);
extern "C" bool retro_duolite_control(unsigned);
extern "C" void retro_duolite_set_present(void(*)(unsigned,unsigned,unsigned));
static retro_hw_render_callback hw{};
static std::map<std::string,std::string> opts;
static SDL_Window* win;
static SDL_Gamepad* pad;
static SDL_AudioStream* pcm;
static GLuint program, sampler;
static int W,H;
static volatile sig_atomic_t stopping;
static std::atomic_bool shutdownRequested{false};
static bool paused, turbo;
static uint64_t paints, samples, dropped, dupes, polls;
static std::string root, states, sys;
static double now(){return SDL_GetTicksNS()*1e-9;}
static void onSignal(int){stopping=1;}
[[noreturn]] static void fail(const char* reason){fprintf(stderr,"2wist: %s (%s)\n",reason,SDL_GetError());_exit(2);}
static void logger(enum retro_log_level l,const char* fmt,...){
    if(l<RETRO_LOG_INFO)return;
    va_list a;va_start(a,fmt);vfprintf(stderr,fmt,a);va_end(a);
}
static bool env(unsigned op,void* arg) {
    switch(op) {
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: static_cast<retro_log_callback*>(arg)->log=logger;return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *static_cast<const char**>(arg)=sys.c_str();return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *static_cast<const char**>(arg)=states.c_str();return true;
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:*static_cast<unsigned*>(arg)=RETRO_HW_CONTEXT_OPENGLES3;return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:*static_cast<unsigned*>(arg)=2;return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:{
        auto* opts2=static_cast<retro_core_options_v2*>(arg);
        for(auto p=opts2->definitions;p && p->key;++p)
            if(p->default_value)opts.emplace(p->key,p->default_value);
        return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE:{
        auto& v=*static_cast<retro_variable*>(arg); auto it=opts.find(v.key);
        v.value=it==opts.end()?nullptr:it->second.c_str();return v.value;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:*static_cast<bool*>(arg)=false;return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:*static_cast<bool*>(arg)=true;return true;
    case RETRO_ENVIRONMENT_SET_HW_RENDER:{
        auto& c=*static_cast<retro_hw_render_callback*>(arg);
        if(c.context_type!=RETRO_HW_CONTEXT_OPENGLES_VERSION && c.context_type!=RETRO_HW_CONTEXT_OPENGLES3)return false;
        GLint major=0,minor=0;glGetIntegerv(GL_MAJOR_VERSION,&major);glGetIntegerv(GL_MINOR_VERSION,&minor);
        if(c.version_major*10+c.version_minor>unsigned(major*10+minor))return false;
        c.get_current_framebuffer=[]()->uintptr_t{return 0;};
        c.get_proc_address=[](const char* n){return reinterpret_cast<retro_proc_address_t>(SDL_GL_GetProcAddress(n));};
        hw=c;return true;
    }
    case RETRO_ENVIRONMENT_SET_GEOMETRY:case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
    case RETRO_ENVIRONMENT_SET_HW_SHARED_CONTEXT:case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY:
    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:return true;
    case RETRO_ENVIRONMENT_SHUTDOWN:shutdownRequested=true;return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE:fprintf(stderr,"2wist: %s\n",static_cast<retro_message*>(arg)->msg);return true;
    default:return false;
    }
}
static GLuint shader(GLenum type,const char* src) {
    GLuint s=glCreateShader(type);
    glShaderSource(s,1,&src,nullptr);glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok)fail("GLES shader");
    return s;
}
static void prepareDisplay(){
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    win=SDL_CreateWindow("2wist",1080,1920,SDL_WINDOW_FULLSCREEN|SDL_WINDOW_OPENGL);
    if(!win||!SDL_GL_CreateContext(win)||!SDL_GetWindowSizeInPixels(win,&W,&H))fail("leased EGL display");
    fprintf(stderr,"2wist display %dx%d GLES %s renderer %s\n",W,H,glGetString(GL_VERSION),glGetString(GL_RENDERER));
    if(W!=1080||H!=1920)fail("upper panel geometry");
    SDL_GL_SetSwapInterval(1);
    const char* vs=R"(#version 300 es
out vec2 tex;
void main(){
    vec2 q=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
    tex=vec2(q.y,1.0-q.x);
    gl_Position=vec4(q*2.0-1.0,0.,1.);
})";
    const char* fs=R"(#version 300 es
precision highp float;
in vec2 tex; uniform sampler2D surface; out vec4 color;
void main(){color=vec4(texture(surface,tex).rgb,1.);}
)";
    program=glCreateProgram();
    for(auto s:{shader(GL_VERTEX_SHADER,vs),shader(GL_FRAGMENT_SHADER,fs)}){glAttachShader(program,s);glDeleteShader(s);}
    glLinkProgram(program);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)fail("GLES link");
    glGenSamplers(1,&sampler);
    glSamplerParameteri(sampler,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glSamplerParameteri(sampler,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glSamplerParameteri(sampler,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glSamplerParameteri(sampler,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);SDL_GL_SwapWindow(win);
}
static void present(unsigned tex,unsigned width,unsigned height){
    static int lastw=0,lasth=0;
    if(!tex||!width||!height)return;
    auto& ar=opts.at("armsx2_aspect_ratio");
    int w=(ar=="Stretch"||ar=="16:9")?H:W*4/3;
    if(lastw!=int(width)||lasth!=int(height)){
        fprintf(stderr,"2wist GS %ux%u -> %dx%d rot270\n",width,height,w,W);lastw=width;lasth=height;
    }
    glBindFramebuffer(GL_FRAMEBUFFER,0);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glViewport(0,(H-w)/2,W,w);glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(program);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,tex);glBindSampler(0,sampler);
    glDrawArrays(GL_TRIANGLES,0,3);
    glBindTexture(GL_TEXTURE_2D,0);glBindSampler(0,0);
#ifdef TWIST_HARDWARE_TEST
    screenshot(W,H,paints);
#endif
    if(!SDL_GL_SwapWindow(win))fail("panel swap");
    ++paints;
}
static void video(const void* data,unsigned,unsigned,size_t){if(!data)++dupes;}
static size_t audio(const int16_t* data,size_t count){
    if(!pcm||paused||turbo)return count;
    if(SDL_GetAudioStreamQueued(pcm)>48000*4/9)dropped+=count;
    else if(SDL_PutAudioStreamData(pcm,data,int(count*4)))samples+=count;
    return count;
}
static void openPad(){
    int n=0;auto* ids=SDL_GetGamepads(&n);
    for(int i=0;i<n && !pad;++i)pad=SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
    fprintf(stderr,"2wist pad %s\n",pad?SDL_GetGamepadName(pad):"absent");
}
static void poll(){
    ++polls;
    SDL_Event e;
    while(SDL_PollEvent(&e)){
        if(e.type==SDL_EVENT_QUIT)stopping=1;
        if(e.type==SDL_EVENT_GAMEPAD_REMOVED&&pad&&!SDL_GamepadConnected(pad)){SDL_CloseGamepad(pad);pad=nullptr;}
        if(e.type==SDL_EVENT_GAMEPAD_ADDED&&!pad)openPad();
    }
    SDL_UpdateGamepads();
}
static int16_t input(unsigned port,unsigned type,unsigned index,unsigned id){
    if(port||!pad||paused||SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_GUIDE))return 0;
#ifdef TWIST_HARDWARE_TEST
    int pressed=testInput(type,index,id,polls);if(pressed>=0)return pressed;
#endif
    if(type==RETRO_DEVICE_ANALOG && index<2 && id<2){
        int v=SDL_GetGamepadAxis(pad,SDL_GamepadAxis(index*2+id));return std::abs(v)<3500?0:v;
    }
    if(type!=RETRO_DEVICE_JOYPAD||id>=16)return 0;
    if(id==12||id==13)return SDL_GetGamepadAxis(pad,id==12?SDL_GAMEPAD_AXIS_LEFT_TRIGGER:SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>8192;
    static constexpr SDL_GamepadButton keys[]={
        SDL_GAMEPAD_BUTTON_SOUTH,SDL_GAMEPAD_BUTTON_WEST,SDL_GAMEPAD_BUTTON_BACK,SDL_GAMEPAD_BUTTON_START,
        SDL_GAMEPAD_BUTTON_DPAD_UP,SDL_GAMEPAD_BUTTON_DPAD_DOWN,SDL_GAMEPAD_BUTTON_DPAD_LEFT,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
        SDL_GAMEPAD_BUTTON_EAST,SDL_GAMEPAD_BUTTON_NORTH,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
        SDL_GAMEPAD_BUTTON_INVALID,SDL_GAMEPAD_BUTTON_INVALID,SDL_GAMEPAD_BUTTON_LEFT_STICK,SDL_GAMEPAD_BUTTON_RIGHT_STICK};
    return SDL_GetGamepadButton(pad,keys[id]);
}

static bool writeAtomic(const std::string& path,const void* buf,size_t len,bool sync=false){
    auto tmp=path+".partial";
    int fd=open(tmp.c_str(),O_WRONLY|O_CLOEXEC|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if(fd<0)return false;
    const char* p=static_cast<const char*>(buf);
    while(len){ssize_t n=write(fd,p,len);if(n<0&&errno==EINTR)continue;if(n<=0)break;len-=n;p+=n;}
    bool ok=!len&&(!sync||fsync(fd)==0);
    if(close(fd)||!ok||rename(tmp.c_str(),path.c_str())){unlink(tmp.c_str());return false;}
    return true;
}
static void publish(const std::string& name,const std::string& value){
    if(!writeAtomic(root+"/"+name,value.data(),value.size()))fail("publish status");
}
static std::string state(bool save,int slot){
    const size_t n=retro_serialize_size();
    if(n<16||n>128u*1024*1024)return "blocked";
    std::string path=states+"/slot-"+std::to_string(slot)+".2wist";
    std::vector<unsigned char> blob(n);
    uint64_t len=0;
    if(save){
        if(!retro_serialize(blob.data(),n))return "failed";
        memcpy(&len,blob.data(),8);
        if(!len||len>n-8)return "failed";
        return writeAtomic(path,blob.data(),size_t(len)+8,true)?"ok":"failed";
    }
    int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    if(fd<0)return errno==ENOENT?"empty":"failed";
    struct stat st{};size_t done=0;
    if(!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_size>=9&&uint64_t(st.st_size)<=n){
        while(done<size_t(st.st_size)){
            ssize_t count=read(fd,blob.data()+done,st.st_size-done);
            if(count<0&&errno==EINTR)continue;
            if(count<=0)break;
            done+=count;
        }
    }
    close(fd);memcpy(&len,blob.data(),8);
    return len>0&&len<=n-8&&done==len+8&&done==size_t(st.st_size)&&retro_unserialize(blob.data(),n)?"ok":"failed";
}
static void commands(){
    const auto req=root+"/control-request";
    if(access(req.c_str(),F_OK))return;
    unsigned seq=0;int slot=0;std::string op;
    std::ifstream f(req);f>>seq>>op>>slot;
    if(!f||!seq||slot<1||slot>5)fail("bad menu request");
    f.close();unlink(req.c_str());
    std::string result="blocked";
    if(op=="pause"||op=="resume"){
        bool desired=op=="pause";
        if(paused==desired||retro_duolite_control(desired?1:0)){
            paused=desired;SDL_ClearAudioStream(pcm);result=paused?"pause_ok":"resume_ok";
        }
    }else if(op=="fast"){
        if(retro_duolite_control(turbo?3:2)){
            turbo=!turbo;SDL_ClearAudioStream(pcm);SDL_GL_SetSwapInterval(turbo?0:1);result=turbo?"fast_on":"fast_off";
        }
    }else if(op=="save"||op=="load")result=state(op=="save",slot);
    publish("control-result",std::to_string(seq)+" "+result+"\n");
}
int main(int argc,char** argv){
    if(argc!=5 || !getenv("BANANA_DRM_LEASE_FD") || !getenv("BANANA_OWNER_GPU_SA_LEASE"))return 64;
    setvbuf(stderr,nullptr,_IOLBF,0);
    root=argv[1];sys=argv[2];states=argv[3];
    std::ifstream file(root+"/options");
    std::string key,value;
    while(getline(file,key)){
        auto pos=key.find('=');
        if(pos!=std::string::npos)opts[key.substr(0,pos)]=key.substr(pos+1);
    }
    if(opts["armsx2_renderer"]!="OpenGL")fail("missing GLES settings");
    signal(SIGINT,onSignal);signal(SIGTERM,onSignal);signal(SIGHUP,onSignal);
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))fail("SDL init");
    prepareDisplay();openPad();
    SDL_AudioSpec spec{SDL_AUDIO_S16,2,48000};
    pcm=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
    if(!pcm||!SDL_ResumeAudioStreamDevice(pcm))fail("stereo output");
    retro_set_environment(env);retro_init();retro_set_video_refresh(video);
    retro_set_audio_sample_batch(audio);retro_set_audio_sample([](int16_t a,int16_t b){int16_t r[]{a,b};audio(r,1);});
    retro_set_input_poll(poll);retro_set_input_state(input);
    retro_game_info info{};info.path=argv[4];
    if(!retro_load_game(&info)||!hw.context_reset)fail("PS2 boot");
    retro_duolite_set_present(present);hw.context_reset();
    const double start=now();double last=start;
    uint64_t prev=0; Totals base{};bool ready=false;
    while(!stopping&&!shutdownRequested){
        commands();
        if(paused){poll();SDL_Delay(6);continue;}
        retro_run();
        if(!paints)SDL_Delay(1);
        if(!ready&&paints){
            publish("control-caps","BANANA_SA_CAPS_V1:quit,save,load,fast\n");publish("ready","");
            fprintf(stderr,"2wist first swap %.3f s\n",now()-start);ready=true;
        }
        if(!ready&&now()-start>55)break;
        if(now()-last>=3.0){
            Totals t{};retro_twist_speed(&t);double elapsed=now()-last;
            double dt=t.seconds-base.seconds;
            double emu=(dt>0&&t.vsyncs>=base.vsyncs)?double(t.vsyncs-base.vsyncs)/dt:0;
            double game=(dt>0&&t.flips>=base.flips)?double(t.flips-base.flips)/dt:0;
            fprintf(stderr,"2wist t=%.2f panel=%.2f vsync=%.2f target=%.2f speed=%.1f%% flips=%.2f swaps=%llu dup=%llu samples=%llu drop=%llu\n",
                now()-start,double(paints-prev)/elapsed,emu,t.rate,t.rate>0?emu*100/t.rate:0,game,
                (unsigned long long)paints,(unsigned long long)dupes,(unsigned long long)samples,(unsigned long long)dropped);
            last=now();prev=paints;base=t;
        }
    }
    if(paused)retro_duolite_control(0);
    retro_unload_game();
    if(hw.context_destroy)hw.context_destroy();
    retro_deinit();
    SDL_DestroyAudioStream(pcm);if(pad)SDL_CloseGamepad(pad);
    SDL_GL_DestroyContext(SDL_GL_GetCurrentContext());SDL_DestroyWindow(win);SDL_Quit();
    fprintf(stderr,"2wist clean shutdown swaps=%llu audio=%llu\n",(unsigned long long)paints,(unsigned long long)samples);
    // The 2wist launcher also exits after explicit VM shutdown. A static
    // worker in the core can still be joinable during ELF finalization.
    fflush(nullptr);_exit(ready?0:2);
}
