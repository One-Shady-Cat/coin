#ifndef TRANSITION_PROBE_H
#define TRANSITION_PROBE_H
#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static const char * diagnostic_stage = "startup";
static int diagnostic_sequence = 0;
static int diagnosticError(Display * d, XErrorEvent * e) {
  char message[256]; XGetErrorText(d, e->error_code, message, sizeof(message));
  std::fprintf(stderr, "X_ERROR stage=%s error=%s code=%d request=%d minor=%d resource=0x%lx serial=%lu\n", diagnostic_stage, message, e->error_code, e->request_code, e->minor_code, e->resourceid, e->serial);
  std::fflush(stderr); std::exit(1);
}
static void mark(const char * stage) {
  diagnostic_stage = stage;
  std::fprintf(stderr,"STEP seq=%d stage=%s context=%p draw=0x%lx read=0x%lx\n", ++diagnostic_sequence,stage,(void*)glXGetCurrentContext(),glXGetCurrentDrawable(),glXGetCurrentReadDrawable());
  std::fflush(stderr);
}
static void syncAt(Display * d, const char * stage) {
  mark(stage); XSync(d,False); std::fprintf(stderr,"SYNC_OK stage=%s\n",stage); std::fflush(stderr);
}
static void describeConfig(Display * d, GLXFBConfig c, const char * name) {
  const int attrs[]={GLX_FBCONFIG_ID,GLX_VISUAL_ID,GLX_DRAWABLE_TYPE,GLX_RENDER_TYPE,GLX_RED_SIZE,GLX_GREEN_SIZE,GLX_BLUE_SIZE,GLX_ALPHA_SIZE,GLX_DEPTH_SIZE,GLX_STENCIL_SIZE,GLX_DOUBLEBUFFER};
  for(int a:attrs){int v=-999;int result=glXGetFBConfigAttrib(d,c,a,&v);std::fprintf(stderr,"CONFIG name=%s attribute=0x%x value=%d result=%d\n",name,a,v,result);}
}
static GLXFBConfig chooseProducer(Display * d, int alpha) {
  int attrs[]={GLX_STENCIL_SIZE,1,GLX_RENDER_TYPE,GLX_RGBA_BIT,GLX_RED_SIZE,8,GLX_GREEN_SIZE,8,GLX_BLUE_SIZE,8,GLX_ALPHA_SIZE,alpha,GLX_DRAWABLE_TYPE,GLX_PBUFFER_BIT,GLX_DEPTH_SIZE,24,None};
  int count=0;GLXFBConfig * configs=glXChooseFBConfig(d,DefaultScreen(d),attrs,&count);
  if(!configs || !count){std::fprintf(stderr,"NO_CONFIG\n");std::exit(77);}
  GLXFBConfig selected=configs[0];
  if(alpha==0){bool found=false;for(int i=0;i<count;++i){int v=-1;glXGetFBConfigAttrib(d,configs[i],GLX_ALPHA_SIZE,&v);if(v==0){selected=configs[i];found=true;break;}}if(!found){XFree(configs);std::exit(77);}}
  XFree(configs);describeConfig(d,selected,"producer");return selected;
}
static void pixelCheck(const unsigned char * pixel,int alpha){
  std::fprintf(stderr,"PIXEL rgba=%u,%u,%u,%u\n",pixel[0],pixel[1],pixel[2],pixel[3]);
  const int expected[]={31,101,233,alpha?71:255};
  for(int i=0;i<4;++i)if(std::abs(int(pixel[i])-expected[i])>1)std::exit(2);
}
#endif
