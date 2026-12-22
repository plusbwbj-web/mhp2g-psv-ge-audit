"""Aggregate measured owner wall times by frame, never sum worker busy into wall."""
from collections import defaultdict
from pathlib import Path
import statistics as S,math
cost=defaultdict(lambda:[0]*7)
for line in Path('work/pcgame/pr182load1/cuLoad.log').open(errors='replace'):
    if not line.startswith('cost '):continue
    f,rep,n,*data=map(int,line.split()[1:])
    v=cost[f,rep,n]
    for i,x in enumerate(data):v[i]+=x
for lo,hi in [(1200,1250),(1350,1400),(1701,1899)]:
    for rep in (1,2):
        for n in (1,2):
            rows=[cost[f,rep,n] for f in range(lo,hi+1)]
            assert all(x[0]>0 for x in rows)
            ms,worker,wait,pages,draws,elements,upload=map(S.mean,zip(*rows))
            p95=sorted(x[0] for x in rows)[math.ceil(len(rows)*.95)-1]
            print(lo,hi,rep,n,'ms p95 busy-sum wait owner-rest',*[round(a/1e6,3) for a in (ms,p95,worker,wait,ms-wait)],'pages draws indices bytes',*[round(x,1) for x in (pages,draws,elements,upload)])
