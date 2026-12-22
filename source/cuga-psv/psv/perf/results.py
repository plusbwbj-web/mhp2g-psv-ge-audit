from pathlib import Path
import statistics as s,math
def stats(values):
    return '%.4f/%.4f/%.4f'%(s.mean(values),s.median(values),sorted(values)[math.ceil(.95*len(values))-1])
for f in sorted(Path('work/pcgame').glob('pr182pages*/cuPages.log')):
    rows=[list(map(int,l.split()[1:])) for l in f.open(errors='replace') if l.startswith('pages ')]
    print(f,len(rows),rows[-1][-1])
    for lo,hi in [(1200,1250),(1350,1400),(1701,1899)]:
        a,b,c=([x[i]/1e6 for x in rows if lo<=x[0]<=hi] for i in (1,2,3))
        if a:print(lo,hi,stats(a),stats(b),'win',sum(y<x for x,y in zip(a,b)),'clock',round(s.mean(c),6))
