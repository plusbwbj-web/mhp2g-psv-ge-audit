import re, statistics as s, json
from pathlib import Path
d=Path('work/cuga-psv/psv/ar7/auto216-20261221-1652')
for n in ('errors.log','bridge.log','tests.log','startup.log'):
    p=d/n; t=p.read_text(errors='replace'); lines=t.splitlines()
    print('==',n,'bytes',p.stat().st_size,'lines',len(lines))
    tags={}
    for l in lines:
        m=re.match(r'\[([a-zA-Z0-9_-]+)\]',l)
        if m: tags[m.group(1)]=tags.get(m.group(1),0)+1
    print('tags',sorted(tags.items(), key=lambda x:-x[1])[:20])
    for key in ('RESULT','entry ','=== Bridge Check 2.16R ===','gxm-finalized','SESSION END','exception','bad_alloc','failed','error'):
        hits=[l for l in lines if key in l]
        if hits:
            print(key,'count',len(hits),'first',hits[0][:200])
            if len(hits)>1: print('  last',hits[-1][:200])
    if n=='bridge.log':
        print('TAIL:')
        print('\n'.join(lines[-30:]))
    if n=='errors.log':
        for tag in ('perf','scene','split','lanes','memory','game-render','boot','pcm','pcm-queue'):
            rows=[l for l in lines if l.startswith('['+tag+'] ')]
            if rows:
                print('TAG',tag,'rows',len(rows))
                print(' first:',rows[0][:220])
                print(' last :',rows[-1][:220])
    if n=='tests.log':
        print('TESTS:')
        print('\n'.join(lines[:20]))
        print('...')
        print('\n'.join(lines[-20:]))
