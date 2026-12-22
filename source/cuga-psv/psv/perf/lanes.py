from prepare import d,p,read,put
q=read(p/'queue.hpp').replace('class Pipeline {','class Pipeline {\n friend class OrderedLanes;')
q=q[:q.rindex('}')]+r'''
// Owner exclusively publishes, retires in sequence and invokes emit.
// Two independent single-consumer queues, no shared mutable GE context.
// At most four pages, no borrowing guest spans or accessing GXM from a worker.
class OrderedLanes {
 Pipeline lanes[2];
 unsigned sent=0, retired=0;
 Pipeline& next(){return lanes[sent&1];}
 Page& front(){auto& w=next();return w.pages[w.posted&1];}
 void publish(){next().publish();++sent;}
 template<class Emit>bool take(Emit& emit){
  auto& w=lanes[retired&1];++retired;
  return w.consume(emit);
 }
public:
 template<class Emit>bool push(const DrawCall& d,void* t,Emit emit){
  auto& p=front();
  p.in[p.count].capture(d,t);++p.count;
  if(p.count<p.in.size())return true;
  publish();return sent-retired<4||take(emit);
 }
 template<class Emit>bool flush(Emit emit){
  if(front().count)publish();
  bool ok=true;
  while(retired!=sent){
   auto guarded=[&](auto&... x){return ok && emit(x...);};
   if(!take(guarded))ok=false;
  }
  return ok;
 }
};
}
'''
put(p/'lanes.hpp',q)
put(p/'lane_renderer.hpp',read(d/'fp215/vita_renderer.hpp').replace('"queue.hpp"','"lanes.hpp"').replace('cugapsv::Pipeline indexed','cugapsv::OrderedLanes indexed'))
put(p/'lane_arm.cpp',read(d/'fp215/psv_media.cpp').replace('"vita_renderer.hpp"','"lane_renderer.hpp"'))
put(p/'lane_arm.ps1',read(p/'arm.ps1').replace('$p/psv_media.cpp','$p/lane_arm.cpp').replace('pages.o','lanes.o'))
put(d/'lane_media.cpp',read(d/'boundary.cpp').replace('"boundary/queue.hpp"','"perf/lanes.hpp"\n#include <deque>\n#include <chrono>').replace('"boundary.hpp"','"lane_media.hpp"'))
h=read(d/'boundary.hpp').replace(' cugapsv::Pipeline pipe;',r'''
 cugapsv::OrderedLanes pipe;
 cugapsv::Pipeline one;
 std::deque<cugapsv::Packet> captured;
 uint64_t oneNs=0,twoNs=0,order=0;
 bool measure()const{
  auto f=baseline::frame;
  return (f>=1190&&f<=1260)||(f>=1340&&f<=1410)||(f>=1690&&f<=1900);
 }
 void compare(){
  if(captured.empty())return;
  auto run=[&](auto& queue,uint64_t& dt){
   using C=std::chrono::steady_clock;
   uint64_t draws=0,elems=0;
   auto count=[&](const auto&,const auto&,const auto& idx){draws++;elems+=idx.size();return true;};
   auto t=C::now();
   for(auto& packet:captured)if(!queue.push(packet.call,packet.texture,count))std::abort();
   if(!queue.flush(count))std::abort();
   dt+=std::chrono::duration_cast<std::chrono::nanoseconds>(C::now()-t).count();
   return std::pair(draws,elems);
  };
  auto a=[&]{return run(one,oneNs);};auto b=[&]{return run(pipe,twoNs);};
  auto k=order++%4;
  if(k==0||k==3){auto u=a();auto v=b();if(u!=v)std::abort();}
  else{auto u=b();auto v=a();if(u!=v)std::abort();}
  captured.clear();
 }
''').replace('if(!pipe.flush([this]', 'if(!pipe.flush([this]').replace(' void join(){',' void join(){').replace(' }\n unsigned boundaries=', '  compare();\n }\n unsigned boundaries=').replace('    if(!pipe.push(d,','    if(measure())captured.emplace_back().capture(d,reinterpret_cast<void*>(uintptr_t(d.texture.address)));\n    if(!pipe.push(d,').replace(' fprintf(stderr,"digest ',r''' if(measure())fprintf(stderr,"pages %u %llu %llu 0 %llu\n",baseline::frame,(unsigned long long)oneNs,(unsigned long long)twoNs,(unsigned long long)order);
 oneNs=twoNs=0;
 fprintf(stderr,"digest ''')
assert 'compare();' in h
put(d/'lane_media.hpp',h)
put(p/'lanebuild.cjs',read(p/'build.cjs').replace('perf_media','lane_media').replace('cuPages','cuLanes'))
put(p/'lanerun.cjs',read(p/'run.cjs').replace('cuPages','cuLanes'))
put(p/'laneresults.py',read(p/'results.py').replace('pr182pages*/cuPages','pr182lanes*/cuLanes').replace(",'clock',round(s.mean(c),6)",""))

