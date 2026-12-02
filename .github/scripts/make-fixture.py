import pathlib,sys,hashlib,json
src=pathlib.Path(sys.argv[1]);out=pathlib.Path(sys.argv[2]);original=(src/'testsuite/scene-texture-background/BackgroundTest.cpp').read_text()
t='#include "transition-probe.h"\n'+original
def replace(a,b):
    global t
    assert t.count(a)==1,a
    t=t.replace(a,b)
replace('  SoDB::init();','  XSetErrorHandler(diagnosticError);\n  SoDB::init();')
replace('void observeProducer(void * userdata, SoAction *)\n{',r'''void observeProducer(void * userdata, SoAction *)
{
  Display * d=glXGetCurrentDisplay();
  syncAt(d,"fixture-producer-entry");
  if(std::getenv("PROBE_FLUSH")) {
    mark("fixture-producer-flush");glFlush();syncAt(d,"fixture-after-flush");
    mark("fixture-producer-finish");glFinish();syncAt(d,"fixture-after-finish");
  }
''')
replace('void readTexture(void * userdata, SoAction *)\n{','void readTexture(void * userdata, SoAction *)\n{\n  syncAt(glXGetCurrentDisplay(),"fixture-consumer-readback");')
replace('  action.apply(root);','  mark("fixture-action-apply");\n  action.apply(root);\n  syncAt(glXGetCurrentDisplay(),"fixture-action-complete");')
replace('  window.visual = glXChooseVisual(window.display, screen, attributes);',r'''  GLXFBConfig selected=nullptr;
  if(std::getenv("PROBE_MATCHED_VISUAL")) {
    selected=chooseProducer(window.display,8);
    window.visual=glXGetVisualFromFBConfig(window.display,selected);
  }else window.visual = glXChooseVisual(window.display, screen, attributes);''')
replace('  window.context = glXCreateContext(window.display, window.visual, nullptr, True);',r'''  window.context=selected?glXCreateNewContext(window.display,selected,GLX_RGBA_TYPE,nullptr,True):glXCreateContext(window.display,window.visual,nullptr,True);''')
replace('  return exercise(backend, window);','  std::fprintf(stderr,"CONSUMER visual=0x%lx depth=%d\\n",window.visual->visualid,window.visual->depth);\n  syncAt(window.display,"fixture-consumer-created");\n  return exercise(backend, window);')
(out/'TransitionFixture.cpp').write_text(t)
(out/'fixture-manifest.json').write_text(json.dumps({'original_sha256':hashlib.sha256(original.encode()).hexdigest(),'diagnostic_sha256':hashlib.sha256(t.encode()).hexdigest(),'scope':'Separate fixture with synchronous phase markers, optional producer flush, optional matched consumer visual; base Coin library untouched.'},indent=2)+'\n')
