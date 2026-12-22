from pathlib import Path
import re
def data(name):
    log=next((Path('work/pcgame')/('pr182'+name)).glob('*.log'))
    h={}
    for line in log.open(errors='replace'):
        if line.startswith('digest '):
            _,f,d=line.split()
            assert int(f) not in h
            h[int(f)]=d
    return h
for ref,test,n in [('vfixnew1',['pages1','pages2','pages3','lanes1','lanes2','lanes3','load1'],1989),('longselA',['longselB'],2049)]:
    h=data(ref)
    assert len(h)==n,(ref,len(h))
    for t in test:
        k=data(t)
        assert k==h,(t,len(k),next((f for f in h if h[f]!=k.get(f)),None))
        print('PASS digest',ref,t,n)
