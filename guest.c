#include <emulibc.h>
#include <waterbox_slots.h>
#include <gl-bridge.h>
#include "core.h"
#include "gfx/gfx_gl.h"
#include "hle/dsound.h"
#include "jvs.h"
#include "funcs.h"
// The NESiCA test menu normally hands control back to the cabinet launcher.
// Resume the arcade path from f_004beb90, skipping the developer menu.
static void test_return(X2Cpu *cpu){
    x2_log("Test mode: returning to startup");
    WR8(0x10a9e97eu,0); // Test latch set by f_00479fa0
    // The menu disposes the input task. Register Test again as in
    // f_004beb90. The arcade callback f_004beaf0 ignores its parameter.
    if(!RD32(0x10a9e9a4u))x2_guest_call(cpu,0x47a040u,0);
    cpu->ecx=0;
    x2_guest_call(cpu,0x479fc0u,0);
    f_004beb70(cpu);
}
#define f_004be4e0 test_return
#include "table.c"
#undef f_004be4e0
#include <string.h>
static const X2GameTables game={x2_func_table,x2_func_count,x2_import_table,x2_import_count,&x2_image,x2_tls_callbacks,"goketsuji"};
// miniBox v3 advances virtual time on sleep, timed waits and clock reads.
ECL_EXPORT const uint32_t __wbx_machine_spec=3;
int mount_zip(const char *);
static bool gpu;
static uint64_t context;
void restore_gpu(void);
static int w=640,h=480;
static uint32_t pixels[1920*1080];
static int16_t audio[1600];
static bool keys[27];
static const char *error="Missing ZIP";
ECL_EXPORT const char *GetLoadError(void){return error;}
ECL_EXPORT void SetGpuBridge(uint64_t addr){gpu=chimera_gl_install((chimera_gl_bridge_fn)addr);}
static GLADapiproc proc(const char *name){return (GLADapiproc)chimera_gl_lookup(name);}
ECL_EXPORT int Init(void){
    char path[1024]="rom";
    if(wbx_slot_count("game") && !wbx_slot_name("game",0,path,sizeof path))return 0;
    error="Expected Gouketsuji NESiCAxLive ZIP with game.exe and data/";
    if(!mount_zip(path))return 0;
    error="Enable the Chimera OpenGL bridge";
    if(!gpu || !gladLoadGL(proc))return 0;
    gfx_gl_init(1280,720);
    context=chimera_gl_context_id();
    gfx_set_external_clock(true);
    x2_boot(&game,".");
    if(RD32(0x839560)==0x40000000u && RD32(0x839564)==0x416de1bdu &&
       RD32(0x839568)==0x40000000u && RD32(0x83956c)==0x416bf975u){
        for(int i=0;i<16;i+=4) WR32(0x839560+i,0);
    }
    error="";
    return 1;
}
ECL_EXPORT void SetButton(int i,int down){if((unsigned)i<27)keys[i]=down;}
static u16 player(int base){
    u16 value=0;
    for(int i=0;i<12;i++)if(keys[base+i])value|=0x8000>>i;
    return value;
}
ECL_EXPORT void FrameAdvance(uint64_t frame){
    jvs_set_inputs(keys[26]?JVS_SYS_TEST:0,player(0),player(13),keys[12],keys[25]);
    if(context!=chimera_gl_context_id()){
        restore_gpu();
        context=chimera_gl_context_id();
    }
    gfx_clock_release(0);
    GLuint tex=0;
    u32 width=0,height=0;
    // A timeout is not a new video frame. Allow virtual sleeps during loads.
    bool ready=false;
    for(int i=0;i<256&&!ready;i++)
        ready=gfx_gl_run_frames(16,&tex,&width,&height);
    if(ready && tex && width && height && width<=1920 && height<=1080){
        GLint prior;
        GLuint fb;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&prior);
        glGenFramebuffers(1,&fb);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,fb);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
        glReadPixels(0,0,width,height,GL_BGRA,GL_UNSIGNED_BYTE,pixels);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,prior);
        glDeleteFramebuffers(1,&fb);
        w=width;h=height;
    }
    float mix[1600]={0};
    x2_dsound_mix(mix,800,48000);
    for(int i=0;i<1600;i++)audio[i]=mix[i]>1?32767:mix[i]<-1?-32768:(int16_t)(mix[i]*32767);
}
ECL_EXPORT uint32_t *GetVideoBgra(void){return pixels;}
ECL_EXPORT int GetVideoWidth(void){return w;}
ECL_EXPORT int GetVideoHeight(void){return h;}
ECL_EXPORT int16_t *GetAudio(void){return audio;}
ECL_EXPORT int GetAudioSampleCount(void){return 800;}
ECL_EXPORT int GetMemoryDomainCount(void){return 1;}
ECL_EXPORT const char *GetMemoryDomainName(int i){return i==0?"Game image":NULL;}
ECL_EXPORT uint8_t *GetMemoryDomainPtr(int i){return i==0?X2P(x2_image.base):NULL;}
ECL_EXPORT int64_t GetMemoryDomainSize(int i){return i==0?x2_image.size:0;}
ECL_EXPORT int GetMemoryDomainWritable(int i){return 0;}
