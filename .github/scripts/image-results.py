import pathlib,json,sys,os,xml.etree.ElementTree as ET
p=pathlib.Path(sys.argv[1]);rows=[]
for f in sorted(p.glob('*.exit')):
    log=f.with_suffix('.log').read_text(errors='replace')
    rows.append({'case':f.stem,'exit':int(f.read_text()),'last_step':next((s for s in reversed(log.splitlines()) if s.startswith('STEP ')),None),'errors':[s for s in log.splitlines() if 'X_ERROR' in s],'pixels':[s for s in log.splitlines() if s.startswith('PIXEL ')],'image_records':[s for s in log.splitlines() if s.startswith(('IMAGE ','GEOMETRY ','CALLER '))]})
primary=[]
for d in sorted(p.glob('original-*')):
    cases=[]
    for c in ET.parse(d/'tests.xml').findall('.//testcase'):
        cases.append({'name':c.attrib['name'],'status':'failed' if c.find('failure') is not None else 'skipped' if c.find('skipped') is not None else 'passed'})
    primary.append({'run':d.name,'cases':cases,'counts':{s:sum(c['status']==s for c in cases) for s in ['passed','failed','skipped']}})
data={'base':'3b454b9f5ea385ba3dfcbed2a3eb9bf6e670fe70','run':os.environ.get('GITHUB_RUN_ID'),'commit':os.environ.get('GITHUB_SHA'),'primary':primary,'diagnostics':rows,'note':'Collection success is not a pbuffer test pass. Source library remains unchanged.'}
(p/'results.json').write_text(json.dumps(data,indent=2)+'\n')
lines=['# Pbuffer image-format and GLX binding controls','',data['note'],'','| Case | Result |','| --- | --- |']
for r in primary:lines.append(f"| {r['run']} | {r['counts']} |")
for r in rows:lines.append(f"| {r['case']} | {r['exit']} |")
(p/'SUMMARY.md').write_text('\n'.join(lines)+'\n')
if os.environ.get('GITHUB_STEP_SUMMARY'):
    with open(os.environ['GITHUB_STEP_SUMMARY'],'a') as f:f.write('\n'.join(lines)+'\n')
