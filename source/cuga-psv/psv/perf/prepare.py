from pathlib import Path
p=Path(__file__).resolve().parent
d=p.parent
def read(f):return f.read_text(encoding='utf-8-sig')
def put(f,s):f.write_text(s,encoding='utf8')
old=read(d/'fp215/gxm.hpp')
assert old.strip()==read(d/'boundary/gxm.hpp').strip()
body=old[old.index('struct IndexBatch'):old.index('#ifdef __vita__',old.index('struct IndexBatch'))]
s=old.replace(' static bool safe(const DrawCall& d,const RawStream& r){',''' // Page-local transform compiler. Never retains geometry or borrowed guest memory.
 Mat world{},view{},projection{},clip{},viewport{},mapped{};
 bool ready=false;
 void prepare(const DrawCall& d){
  const auto s=screenScale(d);
  if(ready && !std::memcmp(&world,&d.world,sizeof(Mat)) &&
      !std::memcmp(&view,&d.view,sizeof(Mat)) &&
      !std::memcmp(&projection,&d.projection,sizeof(Mat)) &&
      !std::memcmp(&viewport,&s,sizeof(Mat)))return;
  world=d.world;view=d.view;projection=d.projection;viewport=s;
  clip=multiply(projection,multiply(view,world));
  mapped=multiply(s,clip);
  ready=true;
 }
 static bool safe(const DrawCall& d,const RawStream& r,const Mat& m){''').replace('  auto m=multiply(d.projection,multiply(d.view,d.world));','').replace('static Mat screen(','static Mat screenScale(').replace('return multiply(s,multiply(d.projection,multiply(d.view,d.world)));','return s;').replace('  Key next{texture,screen(d),','  prepare(d);\n  Key next{texture,mapped,').replace('boundary=!safe(d,raw);','boundary=!safe(d,raw,clip);')
put(p/'gxm.hpp',s)
put(p/'projection.hpp',read(d/'fp215/projection.hpp'))
q=read(d/'fp215/queue.hpp')
assert q.strip()==read(d/'boundary/queue.hpp').strip()
put(p/'queue.hpp',q)
q=q.replace('struct Page {',body.replace('struct IndexBatch','struct OriginalBatch')+'''
inline unsigned long long beforeNs=0,afterNs=0,sequence=0,stampNs=0;
struct Page {
 std::array<Command,128> shadow;
 unsigned oldUsed=0;
''').replace(' void translate(){',' template<class T>void run(std::array<Command,128>& dst,unsigned& size){').replace('  used=0;ok=false;','  auto& used=size;auto& out=dst;used=0;ok=false;').replace('  IndexBatch batch;','  T batch;').replace('  ok=batch.flush(emit);','''  ok=batch.flush(emit);
  if(!ok)std::abort();
 }
 void translate(){
  using C=std::chrono::steady_clock;
  auto ns=[](auto start){return std::chrono::duration_cast<std::chrono::nanoseconds>(C::now()-start).count();};
  auto a=[&]{auto t=C::now();run<OriginalBatch>(shadow,oldUsed);beforeNs+=ns(t);if(!ok)std::abort();};
  auto b=[&]{auto t=C::now();run<IndexBatch>(out,used);afterNs+=ns(t);if(!ok)std::abort();};
  auto t=C::now();stampNs+=ns(t);
  if((sequence++%4==0)||sequence%4==0){a();b();}else{b();a();}
  if(oldUsed!=used)std::abort();
  for(unsigned n=0;n<used;n++){
   auto& x=shadow[n];auto& y=out[n];
   if(!(x.key==y.key)||std::memcmp(&x.key.transform,&y.key.transform,sizeof(Mat))||
     x.i!=y.i||x.v.size()!=y.v.size()||std::memcmp(x.v.data(),y.v.data(),x.v.size()*sizeof(Attribute)))std::abort();
  }''')
put(p/'ab.hpp','#include <chrono>\n'+q)
put(d/'perf_media.cpp',read(d/'boundary.cpp').replace('"boundary/queue.hpp"','"perf/ab.hpp"').replace('"boundary.hpp"','"perf_media.hpp"'))
put(d/'perf_media.hpp',read(d/'boundary.hpp').replace(' fprintf(stderr,"digest ',''' fprintf(stderr,"pages %u %llu %llu %llu %llu\\n",baseline::frame,cugapsv::beforeNs,cugapsv::afterNs,cugapsv::stampNs,cugapsv::sequence);
 cugapsv::beforeNs=cugapsv::afterNs=cugapsv::stampNs=0;
 fprintf(stderr,"digest '''))
put(p/'build.cjs',read(d/'fixed_off.cjs').replace('psv/boundary.cpp','psv/perf_media.cpp').replace('let todo=subset.filter(remake)','let todo=[local+"perf_media.cpp"]').replace('...args.slice(0,1),',"...args.slice(0,1),'-Iwork/cuga-psv/profiles/mhp2g/host',").replace('cuFixed.exe','cuPages.exe'))
put(p/'run.cjs',read(d/'runfixed.cjs').replace('cuFixed','cuPages'))


