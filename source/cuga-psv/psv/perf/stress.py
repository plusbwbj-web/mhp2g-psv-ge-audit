"""Only re-feed captured village GE packet groups to local workers. No guest calls, no device."""
from pathlib import Path
p=Path(__file__).parent
d=p.parent
def read(f):return f.read_text(encoding='utf-8-sig')
q=read(p/'lanes.hpp')
q=q.replace('class Pipeline {','''struct Load {
 unsigned long long worker=0,wait=0,pages=0;
};
inline Load timing;
class Pipeline {''').replace(' bool ok=true;', ' unsigned long long elapsed=0;\n bool ok=true;',1)
q=q.replace('   try{p.translate();}catch(...){p.ok=false;}','''   auto t=std::chrono::steady_clock::now();
   try{p.translate();}catch(...){p.ok=false;}
   p.elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-t).count();''')
q=q.replace('if(running)wait(done);','''if(running){
   auto t=std::chrono::steady_clock::now();wait(done);
   timing.wait+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-t).count();
   timing.worker+=p.elapsed;timing.pages++;
  }''')
(p/'stress.hpp').write_text('#include <chrono>\n'+q)
(d/'stress_media.cpp').write_text(read(d/'lane_media.cpp').replace('perf/lanes.hpp','perf/stress.hpp').replace('lane_media.hpp','stress_media.hpp'))
s=read(d/'lane_media.hpp').replace('  auto run=[&]', '''  for(int rep=1;rep<=2;++rep){
  auto run=[&]''').replace('   uint64_t draws=0,elems=0;','   uint64_t draws=0,elems=0,upload=0;cugapsv::timing={};').replace('const auto&,const auto&,const auto& idx){draws++;','const auto&,const auto& v,const auto& idx){upload+=20*v.size()+2*idx.size()+64;draws++;').replace('   for(auto& packet:captured)','   for(int r=0;r<rep;r++)for(auto& packet:captured)').replace('   dt+=','   dt=').replace('   return std::pair(draws,elems);',r'''   auto m=cugapsv::timing;
   fprintf(stderr,"cost %u %u %u %llu %llu %llu %llu %llu %llu %llu\n",baseline::frame,rep,(&dt==&oneNs)?1u:2u,
      (unsigned long long)dt,m.worker,m.wait,m.pages,(unsigned long long)draws,(unsigned long long)elems,(unsigned long long)upload);
   return std::tuple(draws,elems,upload);''').replace('  auto k=order++%4;','  auto k=(order/2+rep)%4;++order;').replace('  captured.clear();','  }\n  captured.clear();')
(d/'stress_media.hpp').write_text(s)
for n in ('build','run'):
 (p/('stress'+n+'.cjs')).write_text(read(p/('lane'+n+'.cjs')).replace('lane_media','stress_media').replace('cuLanes','cuLoad'))

