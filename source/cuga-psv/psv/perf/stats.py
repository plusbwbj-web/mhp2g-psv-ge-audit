import sys, re, math,json,statistics as s
from pathlib import Path
def measure(path,lo,hi):
    lines=path.read_text(errors='replace').splitlines()
    def parse(tag):
        rows=[list(map(int,x.split()[1:])) for x in lines if x.startswith('['+tag+'] ')]
        d={r[0]:r[1:] for r in rows if lo<=r[0]<=hi}
        if len(d)!=sum(lo<=r[0]<=hi for r in rows):raise ValueError('multiple sessions; separate first')
        return d
    p,t=parse('perf'),parse('split')
    cap={int(x)+i for x in re.findall(r'\[capture-us\] frame=(\d+)', '\n'.join(lines)) for i in (0,1)}
    def summary(keys):
        if not keys:return {}
        w=[p[k][2]/1000 for k in keys]
        res=dict(n=len(keys),ms=s.mean(w),p95=sorted(w)[math.ceil(.95*len(w))-1],max=max(w),fps=1000/s.mean(w))
        for j,name in enumerate(('ge','draw','tex','proj','present','pad','audio'),3):
            res[name]=s.mean(p[k][j] for k in keys)/1000
        res['outside']=res['ms']-res['ge']
        if all(k in t for k in keys):
            for j,name in enumerate(('other','interp','imports','swap','wait')):
                res[name]=s.mean(t[k][j] for k in keys)/1000
            res['residual']=res['outside']-res['interp']
        return {k:round(v,4) for k,v in res.items()}
    out={'window':[lo,hi],'excluded':sorted(cap&p.keys()),'raw':summary(list(p))}
    for j,key in enumerate(('light','detail')):
        out[key]=summary([k for k in p if k not in cap and p[k][1]==j])
    return out
if __name__=='__main__':print(json.dumps(measure(Path(sys.argv[1]),int(sys.argv[2]),int(sys.argv[3]))))
