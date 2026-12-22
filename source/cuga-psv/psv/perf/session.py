"""Read captured local snapshots only. Never infer quest boundaries from GE counts."""
import argparse,statistics as s,re,hashlib,json
from pathlib import Path
from stats import measure
def local(path,lo,hi):
    lines=path.read_text(errors='replace').splitlines()
    result=measure(path,lo,hi)
    metrics=[]
    for line in lines:
        m=re.match(r'\[game-render\] frame=(\d+) calls=(\d+) triangles=(\d+).* submits=(\d+)',line)
        if m and lo<=int(m[1])<=hi:metrics.append(list(map(int,m.groups())))
    result['render_samples']=metrics
    result['warnings_to_check']=[l for l in lines if re.search(r'exception|bad_alloc|failed|fatal|\[stall[^\]]*\]|error=[1-9]|\bgood=0\b',l,re.I)]
    result['session_queue']=[l for l in lines if l.startswith('[pcm-queue]')]
    return result
def pixel(f):
    buf=f.read_bytes()
    m=re.fullmatch(rb'P6\s+960\s+544\s+255\s(.{1566720})',buf,re.S)
    if not m:raise ValueError(f)
    data=m[1]
    return dict(name=f.name,sha256=hashlib.sha256(buf).hexdigest(),avg_rgb=[round(s.mean(data[k::3]),2) for k in range(3)],black_pixels=sum(data[k:k+3]==bytes(3) for k in range(0,len(data),3)))
if __name__=='__main__':
    a=argparse.ArgumentParser()
    a.add_argument('errors',type=Path);a.add_argument('lo',type=int);a.add_argument('hi',type=int)
    a.add_argument('--ppm',nargs='*',type=Path,default=[]);a.add_argument('--bridge',type=Path)
    args=a.parse_args()
    out=local(args.errors,args.lo,args.hi)
    out['pixels']=[pixel(x) for x in args.ppm]
    out['missing_perf_rows']=args.hi-args.lo+1-out['raw'].get('n',0)
    if args.bridge:
        text=args.bridge.read_text(errors='replace').split('=== Bridge Check')[-1]
        rows=[list(map(int,m)) for m in re.findall(r'\[memory\] f(\d+)-\S+ user=(\d+) cdram=(\d+) phycont=(\d+)',text) if args.lo<=int(m[0])<=args.hi]
        out['memory_samples']=rows
    print(json.dumps(out,indent=2))

