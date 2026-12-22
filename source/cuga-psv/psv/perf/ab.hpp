#include <chrono>
#pragma once
#include "gxm.hpp"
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
struct OriginalBatch {
 Key key{};
 RawStream raw;
 std::vector<Attribute> buffer;
 std::vector<unsigned short> index,remap;
 unsigned submits=0,draws=0;
 std::vector<Vertex> clipped;
 bool boundary=false;
 // Keep GE's clip volume separate from the final vita2d depth mapping.
 // AABB support test, conservative for long strips. Defer only safe boxes.
 static bool safe(const DrawCall& d,const RawStream& r){
  if(r.elements.empty())return false;
  const auto& vp=d.viewport;
  if(vp.z_offset<std::abs(vp.z_scale)||vp.z_offset+std::abs(vp.z_scale)>65536.f)return false;
  auto lo=r.vertices[r.elements.front()].position,hi=lo;
  for(auto k:r.elements){
   const auto& p=r.vertices[k].position;
   for(int i=0;i<3;++i){
    if(!std::isfinite(p[i]))return false;
    lo[i]=std::min(lo[i],p[i]);hi[i]=std::max(hi[i],p[i]);
   }
  }
  auto m=multiply(d.projection,multiply(d.view,d.world));
  for(int i=0;i<3;i++)for(int sign:{-1,1}){
   float a=m[15]+sign*m[12+i],scale=1+std::abs(m[15])+std::abs(m[12+i]);
   for(int j=0;j<3;j++){
    float x=m[4*j+3],y=m[4*j+i],n=x+sign*y;
    a+=n*(n<0?hi[j]:lo[j]);
    scale+=(std::abs(x)+std::abs(y))*std::max(std::abs(lo[j]),std::abs(hi[j]));
   }
   if(!(a>1.e-5f*scale))return false;
  }
  return true;
 }
 static bool eligible(const DrawCall& d){
  auto& v=d.viewport;
  return d.raw_vertices&&d.raw_count&&d.raw_count<=65535&&!d.clear_mode&&!d.through&&
    d.primitive==PrimitiveType::TriangleStrip&&d.texture.enabled&&
    (!d.blend.enabled||(d.blend.equation==0&&d.blend.source_factor==2&&d.blend.destination_factor==3))&&
    !v.scissor_x1&&!v.scissor_y1&&v.scissor_x2>=479&&v.scissor_y2>=271;
 }
 static Mat screen(const DrawCall& d){
  const auto& v=d.viewport;
  Mat s{};s[0]=2*v.x_scale;s[5]=2*v.y_scale;s[10]=v.z_scale*(.48f/65535.f);
  s[12]=2*(v.x_offset-v.offset_x);s[13]=2*(v.y_offset-v.offset_y);
  s[14]=v.z_offset*(.48f/65535.f);s[15]=1;
  return multiply(s,multiply(d.projection,multiply(d.view,d.world)));
 }
 template<class Emit>bool flush(Emit emit){
  if(index.empty())return true;
  bool ok=emit(key,buffer,index);index.clear();buffer.clear();++submits;return ok;
 }
 template<class Emit>bool append(const DrawCall& d,void* texture,Emit emit){
  if(!raw.translate(d))return false;
  Key next{texture,screen(d),d.depth.function,d.depth.test_enabled,d.depth.write_enabled,d.blend.enabled};
  boundary=!safe(d,raw);
  if(boundary){
   DrawCall tmp=d;
   tmp.vertices.swap(raw.vertices);
   if(raw.gather)tmp.indices=raw.source;
   bool ok=game_projection::convert(tmp,clipped);
   tmp.vertices.swap(raw.vertices);
   if(!ok||!d.texture.width||!d.texture.height)return false;
   next.transform={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
   ++draws;
   if(clipped.empty())return true;
   if(!(key==next)||index.size()+clipped.size()>8192||buffer.size()+clipped.size()>65535)
    if(!flush(emit))return false;
   key=next;
   for(const auto& v:clipped){
    const auto& a=v.position;
    index.push_back(static_cast<unsigned short>(buffer.size()));
    buffer.push_back({2*a[0],2*a[1],a[2]*(.48f/65535.f),v.texcoord[0]/d.texture.width,v.texcoord[1]/d.texture.height});
   }
   return true;
  }
  if(!(key==next)||index.size()+raw.elements.size()>8192||buffer.size()+d.raw_count>65535)
   if(!flush(emit))return false;
  key=next;++draws;
  remap.assign(d.raw_count,65535);
  const auto& t=d.texture;
  for(auto k:raw.elements){
   auto& j=remap[k];
   if(j==65535){
    auto& v=raw.vertices[k];
    j=static_cast<unsigned short>(buffer.size());
    buffer.push_back({v.position[0],v.position[1],v.position[2],
      v.texcoord[0]*t.scale_u+t.offset_u,v.texcoord[1]*t.scale_v+t.offset_v});
   }
   index.push_back(j);
  }
  return true;
 }
};

inline unsigned long long beforeNs=0,afterNs=0,sequence=0,stampNs=0;
struct Page {
 std::array<Command,128> shadow;
 unsigned oldUsed=0;

 std::array<Packet,128> in;
 std::array<Command,128> out;
 unsigned count=0,used=0;
 bool ok=true;
 template<class T>void run(std::array<Command,128>& dst,unsigned& size){
  auto& used=size;auto& out=dst;used=0;ok=false;
  T batch;
  auto emit=[&](auto& key,auto& v,auto& i){
   if(used==out.size())return false;
   auto& c=out[used++];c.key=key;c.v.swap(v);c.i.swap(i);return true;
  };
  for(unsigned n=0;n<count;n++)if(!batch.append(in[n].call,in[n].texture,emit))return;
  ok=batch.flush(emit);
  if(!ok)std::abort();
 }
 void translate(){
  using C=std::chrono::steady_clock;
  auto ns=[](auto start){return std::chrono::duration_cast<std::chrono::nanoseconds>(C::now()-start).count();};
  auto a=[&]{auto t=C::now();run<OriginalBatch>(shadow,oldUsed);beforeNs+=ns(t);if(!ok)std::abort();};
  auto b=[&]{auto t=C::now();run<IndexBatch>(out,used);afterNs+=ns(t);if(!ok)std::abort();};
  auto t=C::now();stampNs+=ns(t);
  if((sequence++%4==0)||sequence%4==0){a();b();}else{b();a();}
  if(oldUsed!=used){fprintf(stderr,"ab size A=%u B=%u\n",oldUsed,used);std::abort();}
  for(unsigned n=0;n<used;n++){
   auto& x=shadow[n];auto& y=out[n];
   if(!(x.key==y.key)||std::memcmp(&x.key.transform,&y.key.transform,sizeof(Mat))||
     x.i!=y.i||x.v.size()!=y.v.size()||
     std::memcmp(x.v.data(),y.v.data(),x.v.size()*sizeof(Attribute))){
    fprintf(stderr,"ab mismatch n=%u key=%d transform=%d i=%d v=%d vbytes=%d\n",n,
      !(x.key==y.key)?1:0,std::memcmp(&x.key.transform,&y.key.transform,sizeof(Mat))?1:0,
      x.i!=y.i?1:0,x.v.size()!=y.v.size()?1:0,
      std::memcmp(x.v.data(),y.v.data(),x.v.size()*sizeof(Attribute))?1:0);
    std::abort();
   }
  }
 }
};
class Pipeline {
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
   try{p.translate();}catch(...){p.ok=false;}
   signal(done);
  }
 }
 void publish(){auto& p=pages[posted++%2];if(running)signal(ready);else p.translate();}
 template<class Emit>bool consume(Emit emit){
  auto& p=pages[consumed++%2];if(running)wait(done);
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
}
