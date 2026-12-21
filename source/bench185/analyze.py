from pathlib import Path
from statistics import mean,median,quantiles
def data(s,t):
 return {int(x[1]):list(map(int,x[2:])) for x in map(str.split,s.splitlines()) if x and x[0]=='['+t+']'}
base,diag=[Path(f'work/bench{n}/vita{v}/auto.log').read_text(errors='ignore') for n,v in [(175,75),(185,79)]]
p,q=data(base,'perf'),data(diag,'perf');g=data(diag,'sub185')
window=[i for i in range(1405,1713) if i in q and i in p and p[i][:2]==q[i][:2] and p[i][0]==8519 and 5<=i%200<=195]
for mode in [0,1,2]:
 k=[i for i in window if mode==2 or q[i][1]==mode]
 for tag,r in [('175',p),('179',q)]:
  x=[r[i][2]*.001 for i in k]
  print(tag,mode,len(k),*[round(z,4) for z in [mean(x),median(x),quantiles(x,n=20,method='inclusive')[-1],1000/mean(x)]])
 for name,j in zip(['wall','GE','draw','tex','proj'],range(2,7)):
  a,b=[mean(r[i][j] for i in k)*.001 for r in (p,q)]
  print(name,*[round(t,4) for t in (a,b,b-a)])
k=[i for i in window if q[i][1]]

assert len(k)==38 and all(i in g and g[i][1]==8519 and len(g[i])==68 for i in k)
def block(i,j):return g[i][3+j*5:8+j*5]
for f in k:
 assert sum(block(f,j)[0] for j in range(6))+block(f,6)[0]==8519
 assert sum(block(f,j)[0] for j in range(6,13))==8519
for ks in [k,sorted({g[f][0]:f for f in k}.values())]:
 print('frames',len(ks),'unique phases',len(set(g[f][0] for f in ks)))
 print('empty us',mean(g[i][2]/256 for i in ks))
 print('name calls verts samples sampledVerts correctedMsByCall correctedMsByVertex')
 for j,name in enumerate('linear weightedLinear indexed weightedIndexed sparse weightedSparse preDecodeExit postDecodeExit preProjectionExit projectionFail emptyProjection packExit submitted'.split()):
  n,v,m,u,t=map(sum,zip(*(block(i,j) for i in ks)))
  dt=t-sum(block(i,j)[2]*g[i][2]/256 for i in ks)
  print(name,*[round(x,4) for x in (n/len(ks),v/len(ks),m,u,dt*n/max(m,1)/len(ks)/1000,dt*v/max(u,1)/len(ks)/1000)])
 print('tick-only ms',mean(sum(block(i,j)[2] for j in range(6))*6*g[i][2]/256000 for i in ks))
