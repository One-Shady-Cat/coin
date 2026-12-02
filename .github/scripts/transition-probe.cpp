#include "transition-probe.h"
static bool modern_binding=false;
static Bool bindContext(Display * d,GLXDrawable draw,GLXContext ctx){
  return modern_binding?glXMakeContextCurrent(d,draw,draw,ctx):glXMakeCurrent(d,draw,ctx);
}
int main(int argc,char ** argv){
  if(argc!=5)return 2;
  if(std::strcmp(argv[4],"legacy")!=0 && std::strcmp(argv[4],"modern")!=0)return 2;
  modern_binding=std::strcmp(argv[4],"modern")==0;
  std::fprintf(stderr,"BINDING api=%s\n",modern_binding?"glXMakeContextCurrent":"glXMakeCurrent");
  const char * consumer=argv[1];int alpha=std::atoi(argv[2]);const char * operation=argv[3];
  Display * d=XOpenDisplay(nullptr);if(!d)return 77;XSetErrorHandler(diagnosticError);
  GLXFBConfig config=chooseProducer(d,alpha);syncAt(d,"producer-config");
  GLXContext cc=nullptr;Window w=0;Colormap cmap=0;XVisualInfo * vi=nullptr;
  if(std::strcmp(consumer,"none")!=0){
    if(std::strcmp(consumer,"matched")==0){vi=glXGetVisualFromFBConfig(d,config);cc=glXCreateNewContext(d,config,GLX_RGBA_TYPE,nullptr,True);}
    else{int a[]={GLX_RGBA,GLX_DEPTH_SIZE,24,None};vi=glXChooseVisual(d,DefaultScreen(d),a);if(vi)cc=glXCreateContext(d,vi,nullptr,True);}
    if(!vi||!cc)return 77;
    cmap=XCreateColormap(d,RootWindow(d,vi->screen),vi->visual,AllocNone);
    XSetWindowAttributes options={};options.colormap=cmap;
    w=XCreateWindow(d,RootWindow(d,vi->screen),0,0,32,32,0,vi->depth,InputOutput,vi->visual,CWColormap,&options);
    std::fprintf(stderr,"CONSUMER visual=0x%lx depth=%d mode=%s\n",vi->visualid,vi->depth,consumer);
    mark("consumer-make-current");if(!bindContext(d,w,cc))return 2;syncAt(d,"consumer-current");
  }
  int pbattrs[]={GLX_PBUFFER_WIDTH,16,GLX_PBUFFER_HEIGHT,16,None};
  GLXPbuffer pb=glXCreatePbuffer(d,config,pbattrs);GLXContext pc=glXCreateNewContext(d,config,GLX_RGBA_TYPE,nullptr,True);
  if(!pb||!pc)return 77;
  syncAt(d,"producer-created");mark("producer-make-current");if(!bindContext(d,pb,pc))return 2;syncAt(d,"producer-current");
  std::fprintf(stderr,"PROVIDER vendor=%s renderer=%s version=%s\n",glGetString(GL_VENDOR),glGetString(GL_RENDERER),glGetString(GL_VERSION));
  bool draw=std::strcmp(operation,"no-clear")!=0;
  if(draw){mark("producer-clear");glClearColor(31/255.f,101/255.f,233/255.f,71/255.f);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);syncAt(d,"after-clear");}
  unsigned char pixel[4]={};
  if(std::strcmp(operation,"read-first")==0){mark("producer-read-before-flush");glReadPixels(0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);syncAt(d,"after-read-before-flush");pixelCheck(pixel,alpha);}
  mark("producer-flush");glFlush();syncAt(d,"after-flush");
  mark("producer-finish");glFinish();syncAt(d,"after-finish");
  if(draw){mark("producer-read");glReadPixels(0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);syncAt(d,"after-read");pixelCheck(pixel,alpha);}
  if(glGetError()!=GL_NO_ERROR)return 2;
  mark("producer-release");if(!bindContext(d,None,nullptr))return 2;syncAt(d,"after-release");
  if(cc){mark("consumer-restore");if(!bindContext(d,w,cc))return 2;syncAt(d,"after-consumer-restore");if(glXGetCurrentContext()!=cc||glXGetCurrentDrawable()!=w)return 2;bindContext(d,None,nullptr);}
  mark("cleanup");glXDestroyContext(d,pc);glXDestroyPbuffer(d,pb);if(cc)glXDestroyContext(d,cc);if(w)XDestroyWindow(d,w);if(cmap)XFreeColormap(d,cmap);if(vi)XFree(vi);syncAt(d,"cleanup-complete");XCloseDisplay(d);std::puts("PASS GLX transition and pixel controls");return 0;
}
