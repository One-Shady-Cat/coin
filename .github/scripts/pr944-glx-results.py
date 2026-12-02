import hashlib, json, os, pathlib, subprocess, sys, xml.etree.ElementTree as ET

def write(path, data):
    path.write_text(json.dumps(data, indent=2)+'\n')

def tree(path):
    raw=subprocess.check_output(['git','-C',str(path),'ls-tree','-rz','HEAD'])
    return {entry.split(b'\t',1)[1].decode():entry.split(b'\t',1)[0].decode() for entry in raw.split(b'\0') if entry}

def cases(path):
    rows=[]
    for c in ET.parse(path).findall('.//testcase'):
        status='failed' if c.find('failure') is not None else 'skipped' if c.find('skipped') is not None else 'passed'
        rows.append({'name':c.attrib['name'],'status':status,'seconds':c.attrib.get('time')})
    return rows

mode=sys.argv[1]
if mode=='manifest':
    root=pathlib.Path(sys.argv[2]); out=pathlib.Path(sys.argv[3])
    trees={label:tree(root/label) for label in ('base','pr944')}
    diff=sorted(p for p in set(trees['base'])|set(trees['pr944']) if trees['base'].get(p)!=trees['pr944'].get(p))
    assert diff==['src/actions/SoRayPickAction.cpp'], diff
    write(out/'source-manifest.json',{'trees':trees,'differing_files':diff})
elif mode=='order':
    out=pathlib.Path(sys.argv[2])
    names={label:[t['name'] for t in json.loads((out/label/'test-inventory.json').read_text())['tests']] for label in ('base','pr944')}
    assert names['base']==names['pr944']
    index=names['base'].index('SceneTexture2BackgroundPbuffer')+1
    write(out/'preceding-tests.json',names['base'][:index])
    (out/'pbuffer-index.txt').write_text(str(index)+'\n')
elif mode=='fixture':
    source=pathlib.Path(sys.argv[2])/'testsuite/scene-texture-background/BackgroundTest.cpp'
    out=pathlib.Path(sys.argv[3])
    original=source.read_text()
    text='#include "pr944-glx-diagnostics.h"\n'+original
    additions={
      'void observeProducer(void * userdata, SoAction *)\n{\n':'void observeProducer(void * userdata, SoAction *)\n{\n  describeCurrentGLX("producer");\n',
      'void readTexture(void * userdata, SoAction *)\n{\n':'void readTexture(void * userdata, SoAction *)\n{\n  describeCurrentGLX("consumer-readback");\n',
      '    display = glXGetCurrentDisplay();':'    display = glXGetCurrentDisplay();\n    describeCurrentGLX("capability-probe");',
      '  return exercise(backend, window);':'  describeCurrentGLX("consumer-created");\n  std::fprintf(stderr, "GLX_DIAGNOSTIC consumer_visual=0x%lx consumer_depth=%d\\n", window.visual->visualid, window.visual->depth);\n  return exercise(backend, window);'
    }
    for before,after in additions.items():
        assert text.count(before)==1, before
        text=text.replace(before,after)
    (out/'BackgroundDiagnostic.cpp').write_text(text)
    write(out/'fixture-manifest.json',{'original_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'diagnostic_sha256':hashlib.sha256(text.encode()).hexdigest(),'scope':'Extra queries in a separate fixture only; not primary pass/fail evidence'})
elif mode=='summarize':
    out=pathlib.Path(sys.argv[2]); runs=[]
    for label in ('base','pr944'):
        for name in ('full','prefix-1','prefix-2'):
            directory=out/label/name
            rows=cases(directory/'tests.xml')
            log=(directory/'ctest.log').read_text()
            runs.append({'source':label,'run':name,'exit':int((directory/'ctest.exit').read_text()),'counts':{s:sum(r['status']==s for r in rows) for s in ('passed','failed','skipped')},'cases':rows,'x_shm_badmatch':'BadMatch' in log and 'X_ShmPutImage' in log})
    evidence={'run_id':os.environ['GITHUB_RUN_ID'],'harness_commit':os.environ['GITHUB_SHA'],'base':'3b454b9f5ea385ba3dfcbed2a3eb9bf6e670fe70','pr944':'7fa5a78ec0a470297e51d631b239a89b6a4d114b','one_runner':True,'runs':runs,'independence_supported_for_reproduced_error':all(r['x_shm_badmatch'] for r in runs),'note':'A successful diagnostic workflow means evidence collection completed, not that Coin tests passed.'}
    write(out/'comparison.json',evidence)
    lines=['# PR #944 same-runner comparison','',evidence['note'],'','| Source | Run | Passed | Failed | Skipped | Same XShm BadMatch |','| --- | --- | ---: | ---: | ---: | --- |']
    for r in runs:
        c=r['counts']; lines.append(f"| {r['source']} | {r['run']} | {c['passed']} | {c['failed']} | {c['skipped']} | {r['x_shm_badmatch']} |")
    lines+=['',f"Repeated on both unchanged base and PR: {evidence['independence_supported_for_reproduced_error']}.",'','Extra GLX queries were collected only after unmodified full-suite and prefix runs.']
    (out/'SUMMARY.md').write_text('\n'.join(lines)+'\n')
    if os.environ.get('GITHUB_STEP_SUMMARY'):
        with open(os.environ['GITHUB_STEP_SUMMARY'],'a') as f: f.write('\n'.join(lines)+'\n')
else:
    raise ValueError(mode)
