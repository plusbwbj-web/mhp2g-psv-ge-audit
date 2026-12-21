#pragma once
#include "gxm.hpp"
#include "meter.hpp"
#include <atomic>
#ifdef __vita__
#include <psp2/kernel/threadmgr.h>
#else
#include <thread>
#include <mutex>
#include <condition_variable>
#endif
namespace cugapsv {
// Guest pointers only exist during the GE callback. Capture bytes, not views.
// The worker never dereferences a texture token or calls GXM / Cuga Runtime.
struct Packet {
 DrawCall call;
 std::vector<unsigned char> bytes;
 std::array<float,96> bones{};
 void* texture{};
 void capture(const DrawCall& src,void* tex){
  auto& d=call;
  d.world=src.world;d.view=src.view;d.projection=src.projection;
  d.blend=src.blend;d.depth=src.depth;d.viewport=src.viewport;d.primitive=src.primitive;
  d.indices=src.indices;d.texture=src.texture;d.vertex_type=src.vertex_type;
  d.raw_stride=src.raw_stride;d.raw_count=src.raw_count;
  bytes.assign(src.raw_vertices,src.raw_vertices+size_t(d.raw_stride)*d.raw_count);
  if(src.bone_matrices)std::memcpy(bones.data(),src.bone_matrices,sizeof(bones));
  d.raw_vertices=bytes.data();d.bone_matrices=bones.data();texture=tex;
 }
};
struct Command {
 Key key;
 std::vector<Attribute> v;
 std::vector<unsigned short> i;
};
struct Page {
 std::array<Packet,128> in;
 std::array<Command,128> out;
 unsigned count=0,used=0;
 bool probe=false;lane_meter::us elapsed=0;
 bool ok=true;
 void translate(){
  used=0;ok=false;
  IndexBatch batch;
  auto emit=[&](auto& key,auto& v,auto& i){
   if(used==out.size())return false;
   auto& c=out[used++];c.key=key;c.v.swap(v);c.i.swap(i);return true;
  };
  for(unsigned n=0;n<count;n++)if(!batch.append(in[n].call,in[n].texture,emit))return;
  ok=batch.flush(emit);
 }
};
class Pipeline {
 friend class OrderedLanes;
 Page pages[2];
 unsigned posted=0,consumed=0;
 std::atomic<bool> stop{false};
 bool running=false;
#ifdef __vita__
 int tid=-1;
 struct Gate {int id=-1;std::atomic<unsigned> produced{0};unsigned taken=0;};
 Gate ready,done;
 static int entry(SceSize,void* p){return (*static_cast<Pipeline**>(p))->loop();}
 void signal(Gate& g){
  g.produced.fetch_add(1,std::memory_order_release);
  sceKernelSignalSema(g.id,1);
 }
 void wait(Gate& g){
  while(g.produced.load(std::memory_order_acquire)==g.taken){
   SceUInt timeout=5000;
   sceKernelWaitSema(g.id,1,&timeout);
  }
  ++g.taken;
 }
#else
 struct Gate {std::mutex m; std::condition_variable cv;unsigned n=0;};
 Gate ready,done;std::thread thread;
 void signal(Gate& g){{std::lock_guard<std::mutex> l(g.m);++g.n;}g.cv.notify_one();}
 void wait(Gate& g){std::unique_lock<std::mutex> l(g.m);g.cv.wait(l,[&]{return g.n;});--g.n;}
#endif
 int loop(){
  for(unsigned n=0;;++n){
   wait(ready);if(stop.load())return 0;
   auto& p=pages[n%2];
   auto t=p.probe?lane_meter::now():0;
   try{p.translate();}catch(...){p.ok=false;}
   if(p.probe)p.elapsed=lane_meter::now()-t;
   signal(done);
  }
 }
 unsigned lane=0;
 void publish(){
  auto& p=pages[posted++%2];p.probe=lane_meter::m.sample;
  if(running)signal(ready);
  else{
   auto t=p.probe?lane_meter::now():0;p.translate();
   if(p.probe){p.elapsed=lane_meter::now()-t;++lane_meter::m.sync;}
  }
 }
 template<class Emit>bool consume(Emit emit){
  auto& p=pages[consumed++%2];auto t=p.probe?lane_meter::now():0;
  if(running)wait(done);
  if(p.probe){
   if(running)lane_meter::m.block+=lane_meter::now()-t;
   lane_meter::m.worker[lane]+=p.elapsed;++lane_meter::m.n[lane];
  }
  p.count=0;if(!p.ok)return false;
  for(unsigned n=0;n<p.used;n++){
   auto& c=p.out[n];if(!emit(c.key,c.v,c.i))return false;
  }
  return true;
 }
public:
 Pipeline(){
#ifdef __vita__
  ready.id=sceKernelCreateSema("CugaInput",0,0,4,nullptr);
  done.id=sceKernelCreateSema("CugaOutput",0,0,4,nullptr);
  if(ready.id<0||done.id<0)return;
  tid=sceKernelCreateThread("CugaGE",entry,0x10000100,65536,0,0,nullptr);
  Pipeline* self=this;
  running=tid>=0&&sceKernelStartThread(tid,sizeof(self),&self)>=0;
#else
  thread=std::thread([this]{loop();});running=true;
#endif
 }
 ~Pipeline(){
  if(running){
   stop=true;signal(ready);
#ifdef __vita__
   sceKernelWaitThreadEnd(tid,nullptr,nullptr);
#else
   thread.join();
#endif
  }
#ifdef __vita__
  if(tid>=0)sceKernelDeleteThread(tid);
  if(ready.id>=0)sceKernelDeleteSema(ready.id);
  if(done.id>=0)sceKernelDeleteSema(done.id);
#endif
 }
 template<class Emit>bool push(const DrawCall& d,void* tex,Emit emit){
  auto& p=pages[posted%2];
  p.in[p.count].capture(d,tex);
  if(++p.count<p.in.size())return true;
  publish();return posted-consumed<2||consume(emit);
 }
 template<class Emit>bool flush(Emit emit){
  if(pages[posted%2].count)publish();
  bool ok=true;
  while(consumed!=posted)if(!consume(emit))ok=false;
  return ok;
 }
};

// Owner exclusively publishes, retires in sequence and invokes emit.
// Two independent single-consumer queues, no shared mutable GE context.
// At most four pages, no borrowing guest spans or accessing GXM from a worker.
class OrderedLanes {
 Pipeline lanes[2];
 unsigned sent=0, retired=0;
 Pipeline& next(){return lanes[sent&1];}
 Page& front(){auto& w=next();return w.pages[w.posted&1];}
 void publish(){next().lane=sent&1;next().publish();++sent;}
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
