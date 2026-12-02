#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <stdio.h>
#include <stdlib.h>

/* Diagnostic observer only: forward every original argument unchanged. */
static void describe(const char * api, Display * d, Drawable target, XImage * image,
                     int sx, int sy, int dx, int dy, unsigned width, unsigned height)
{
  fprintf(stderr,"IMAGE api=%s target=0x%lx depth=%d bpp=%d format=%d byte_order=%d bitmap_unit=%d bitmap_pad=%d bytes_per_line=%d image_width=%d image_height=%d red=0x%lx green=0x%lx blue=0x%lx src=%d,%d dest=%d,%d size=%u,%u\n",
          api,target,image->depth,image->bits_per_pixel,image->format,image->byte_order,
          image->bitmap_unit,image->bitmap_pad,image->bytes_per_line,image->width,image->height,
          image->red_mask,image->green_mask,image->blue_mask,sx,sy,dx,dy,width,height);
  fflush(stderr);
  Window root=0;int x=0,y=0;unsigned w=0,h=0,border=0,depth=0;
  fprintf(stderr,"GEOMETRY_ENTER target=0x%lx\n",target);fflush(stderr);
  Status ok=XGetGeometry(d,target,&root,&x,&y,&w,&h,&border,&depth);
  fprintf(stderr,"GEOMETRY target=0x%lx ok=%d depth=%u size=%u,%u root=0x%lx next_request=%lu\n",target,ok,depth,w,h,root,NextRequest(d));
  void * frames[16];int count=backtrace(frames,16);
  for(int i=1;i<count;++i){Dl_info info={0};if(dladdr(frames[i],&info))fprintf(stderr,"CALLER index=%d module=%s symbol=%s offset=0x%lx\n",i,info.dli_fname?info.dli_fname:"?",info.dli_sname?info.dli_sname:"?",(unsigned long)((char*)frames[i]-(char*)info.dli_fbase));}
  fflush(stderr);
}

Bool XShmPutImage(Display * d, Drawable target, GC gc, XImage * image,
                 int sx,int sy,int dx,int dy,unsigned width,unsigned height,Bool send_event)
{
  typedef Bool (*Function)(Display*,Drawable,GC,XImage*,int,int,int,int,unsigned,unsigned,Bool);
  Function next=(Function)dlsym(RTLD_NEXT,"XShmPutImage");
  if(!next){
    /* GLVND may load Mesa's Xext dependency with local visibility. Resolve
       the original implementation through its own library handle. */
    void * library=dlopen("libXext.so.6",RTLD_LAZY|RTLD_LOCAL);
    if(library) next=(Function)dlsym(library,"XShmPutImage");
  }
  if(!next){fprintf(stderr,"TRACE_SETUP_ERROR XShmPutImage\n");exit(3);}
  describe("XShmPutImage",d,target,image,sx,sy,dx,dy,width,height);
  return next(d,target,gc,image,sx,sy,dx,dy,width,height,send_event);
}

int XPutImage(Display * d, Drawable target, GC gc, XImage * image,
              int sx,int sy,int dx,int dy,unsigned width,unsigned height)
{
  typedef int (*Function)(Display*,Drawable,GC,XImage*,int,int,int,int,unsigned,unsigned);
  Function next=(Function)dlsym(RTLD_NEXT,"XPutImage");
  if(!next){fprintf(stderr,"TRACE_SETUP_ERROR XPutImage\n");exit(3);}
  describe("XPutImage",d,target,image,sx,sy,dx,dy,width,height);
  return next(d,target,gc,image,sx,sy,dx,dy,width,height);
}
