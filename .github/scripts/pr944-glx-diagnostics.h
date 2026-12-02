// Additional queries belong only to a separate diagnostic test executable.
// The original full-suite and prefix controls remain unchanged.
#include <GL/glx.h>
#include <cstdio>

static void describeCurrentGLX(const char * stage)
{
  Display * display = glXGetCurrentDisplay();
  GLXContext context = glXGetCurrentContext();
  GLXDrawable drawable = glXGetCurrentDrawable();
  std::fprintf(stderr, "GLX_DIAGNOSTIC stage=%s context=%p drawable=0x%lx\n",
               stage, reinterpret_cast<void *>(context),
               static_cast<unsigned long>(drawable));
  if (!display || !context) return;
  std::fprintf(stderr, "GLX_DIAGNOSTIC vendor=%s renderer=%s version=%s direct=%d\n",
               glGetString(GL_VENDOR), glGetString(GL_RENDERER),
               glGetString(GL_VERSION), int(glXIsDirect(display, context)));
  int screen = DefaultScreen(display), id = -1;
  int result = glXQueryContext(display, context, GLX_FBCONFIG_ID, &id);
  std::fprintf(stderr, "GLX_DIAGNOSTIC fbconfig_query=%d fbconfig=%d screen=%d\n",
               result, id, screen);
  int count = 0;
  GLXFBConfig * configs = glXGetFBConfigs(display, screen, &count);
  for (int i = 0; configs && i < count; ++i) {
    int candidate = -1;
    glXGetFBConfigAttrib(display, configs[i], GLX_FBCONFIG_ID, &candidate);
    if (candidate != id) continue;
    const int attributes[] = {GLX_VISUAL_ID, GLX_DRAWABLE_TYPE, GLX_RENDER_TYPE,
      GLX_RED_SIZE, GLX_GREEN_SIZE, GLX_BLUE_SIZE, GLX_ALPHA_SIZE,
      GLX_DEPTH_SIZE, GLX_STENCIL_SIZE, GLX_DOUBLEBUFFER,
      GLX_MAX_PBUFFER_WIDTH, GLX_MAX_PBUFFER_HEIGHT, GLX_MAX_PBUFFER_PIXELS};
    for (unsigned j = 0; j < sizeof(attributes)/sizeof(attributes[0]); ++j) {
      int value = -1;
      int status = glXGetFBConfigAttrib(display, configs[i], attributes[j], &value);
      std::fprintf(stderr, "GLX_DIAGNOSTIC attribute=0x%x value=%d status=%d\n",
                   attributes[j], value, status);
    }
    XVisualInfo * visual = glXGetVisualFromFBConfig(display, configs[i]);
    if (visual) {
      std::fprintf(stderr, "GLX_DIAGNOSTIC visual=0x%lx x_depth=%d\n",
                   visual->visualid, visual->depth);
      XFree(visual);
    }
  }
  if (configs) XFree(configs);
  std::fflush(stderr);
}
