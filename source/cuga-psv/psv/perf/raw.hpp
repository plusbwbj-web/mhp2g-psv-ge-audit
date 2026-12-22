#pragma once
#include "gpu/triangle_indices.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace cugapsv {
using namespace mhp2g::gpu;
// PC-only A/B/stage harness. CUGA_GATHER=1 selects B (decode only referenced
// vertices); default is A (current full-span decode). The PSV run216 copy is
// untouched and does not include this file.
struct Stage {
 std::atomic<unsigned long long> raw_validate{0},raw_index{0},raw_init{0},raw_decode{0},raw_skin{0},raw_mismatch{0},raw_other{0},raw_total{0};
 std::atomic<unsigned long long> prepare{0},safe{0},boundary{0},pack{0},flush{0},append_other{0},append_total{0};
 std::atomic<unsigned long long> page{0},pages{0};
};
inline Stage stage;
inline std::atomic<bool> stage_pause{false};
inline thread_local bool stage_in_page=false;
inline bool raw_gather(){
 static const bool g=std::getenv("CUGA_GATHER")!=nullptr;
 return g;
}
inline bool stage_enabled(){
 static const bool g=std::getenv("CUGA_STAGE")!=nullptr;
 return g;
}
inline bool stage_active(){
 return stage_enabled() && stage_in_page && !stage_pause.load(std::memory_order_relaxed);
}
inline unsigned long long now_ns(){
 if(!stage_active())return 0;
 return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline void add_ns(std::atomic<unsigned long long>& a,unsigned long long t0,unsigned long long t1){
 if(t1>t0)a.fetch_add(t1-t0,std::memory_order_relaxed);
}
inline void add_ns(std::atomic<unsigned long long>& a,unsigned long long v){
 if(v)a.fetch_add(v,std::memory_order_relaxed);
}
// Only the worker Page::translate is production work. The harness' reference
// decoding, candidate projection and 1-lane/2-lane compare calls run outside a
// page (or with stage_pause set) and must not pollute the stage segments.
struct StagePage {
 unsigned long long t0=0;
 bool active=false;
 StagePage(){
  if(stage_enabled()&&!stage_pause.load(std::memory_order_relaxed)){
   stage_in_page=true;++stage.pages;active=true;t0=now_ns();
  }
 }
 ~StagePage(){
  if(active){
   add_ns(stage.page,t0,now_ns());
   stage_in_page=false;
  }
 }
};
struct StageAccumulator {
 std::atomic<unsigned long long>* target;
 unsigned long long t0;
 explicit StageAccumulator(std::atomic<unsigned long long>& a):target(&a),t0(now_ns()){}
 ~StageAccumulator(){ if(t0)add_ns(*target,t0,now_ns()); }
};
// CPU conformance model of profiles/mhp2g/shaders/ge.vert raw input.
// Only position and UV are consumed by the unlit PSV material.
inline float component(const unsigned char* p,unsigned t,bool sign){
 if(t==3){float v;std::memcpy(&v,p,4);return v;}
 if(t==2){unsigned short v;std::memcpy(&v,p,2);return (sign?int(short(v)):int(v))*(1.f/32768);}
 return (sign?int((signed char)*p):int(*p))*(1.f/128);
}
inline unsigned width(unsigned t){return t==3?4:t;}
struct RawStream {
 std::vector<unsigned short> elements;
 std::vector<Vertex> vertices;
 // B only: source = the original DrawCall.indices mapped into the compact
 // vertex slots; empty in A (the caller keeps DrawCall.indices).
 std::vector<unsigned short> source;
 bool gather=false;
 unsigned calls=0,weighted=0,indices=0,mismatch=0;
 bool translate(const DrawCall& d){
  const unsigned long long total0=now_ns();
  gather=raw_gather();
  if(!d.raw_vertices||!d.raw_count||!d.raw_stride){add_ns(stage.raw_total,total0,now_ns());return false;}
  const unsigned long long v0=now_ns();
  const unsigned type=d.vertex_type,uv=type&3,p=(type>>7)&3,w=(type>>9)&3,n=((type>>14)&7)+1;
  auto f=vertex_format(type);
  if(!p||f.stride!=d.raw_stride||f.position_offset+3*width(p)>f.stride||
    (uv&&f.texcoord_offset+2*width(uv)>f.stride)||(w&&(!d.bone_matrices||f.weight_offset+n*width(w)>f.stride))){
   add_ns(stage.raw_validate,v0,now_ns());add_ns(stage.raw_total,total0,now_ns());return false;
  }
  add_ns(stage.raw_validate,v0,now_ns());
  const unsigned long long i0=now_ns();
  if(!triangle_indices(d.primitive,d.indices.empty()?d.raw_count:d.indices.size(),d.indices,d.raw_count,elements)){
   add_ns(stage.raw_index,i0,now_ns());add_ns(stage.raw_total,total0,now_ns());return false;
  }
  add_ns(stage.raw_index,i0,now_ns());
  ++calls;weighted+=bool(w);indices+=elements.size();

  std::vector<unsigned> unique;
  const unsigned long long init0=now_ns();
  if(gather){
   std::vector<unsigned short> slot(d.raw_count,65535);
   for(auto k:elements)if(slot[k]==65535){slot[k]=static_cast<unsigned short>(unique.size());unique.push_back(k);}
   for(auto k:d.indices)if(slot[k]==65535){slot[k]=static_cast<unsigned short>(unique.size());unique.push_back(k);}
   vertices.resize(unique.size());
   for(auto& k:elements)k=slot[k];
   if(!d.indices.empty()){
    source.resize(d.indices.size());
    for(size_t i=0;i<d.indices.size();++i)source[i]=slot[d.indices[i]];
   }
   add_ns(stage.raw_init,init0,now_ns());
  }else{
   vertices.resize(d.raw_count);
   add_ns(stage.raw_init,init0,now_ns());
  }

  const unsigned long long loop0=now_ns();
  unsigned long long skin_ns=0,mismatch_ns=0;
  const auto decode_one=[&](unsigned i,unsigned slot){
   auto src=d.raw_vertices+i*f.stride;
   auto& v=vertices[slot];v=Vertex{};
   for(unsigned j=0;j<3;++j)v.position[j]=component(src+f.position_offset+j*width(p),p,true);
   if(uv)for(unsigned j=0;j<2;++j)v.texcoord[j]=component(src+f.texcoord_offset+j*width(uv),uv,false);
   if(w){
    const auto s0=now_ns();
    auto pos=v.position;v.position={0,0,0,1};
    for(unsigned b=0;b<n;++b){
     float a=component(src+f.weight_offset+b*width(w),w,false);
     if(a==0)continue;
     auto m=d.bone_matrices+12*b;
     for(unsigned j=0;j<3;++j)v.position[j]+=a*(pos[0]*m[j]+pos[1]*m[3+j]+pos[2]*m[6+j]+m[9+j]);
    }
    skin_ns+=now_ns()-s0;
   }
   if(i<d.vertices.size()){
    const auto m0=now_ns();
    if(d.vertices[i].position!=v.position||d.vertices[i].texcoord!=v.texcoord)++mismatch;
    mismatch_ns+=now_ns()-m0;
   }
  };
  if(gather){
   for(unsigned m=0;m<unique.size();++m)decode_one(unique[m],m);
  }else{
   for(unsigned i=0;i<d.raw_count;++i)decode_one(i,i);
  }
  const unsigned long long loop_end=now_ns();
  const unsigned long long loop=loop_end-loop0;
  add_ns(stage.raw_skin,skin_ns);
  add_ns(stage.raw_mismatch,mismatch_ns);
  add_ns(stage.raw_decode,loop>skin_ns+mismatch_ns?loop-skin_ns-mismatch_ns:0);
  const unsigned long long total=now_ns();
  const unsigned long long known=stage.raw_validate.load(std::memory_order_relaxed) +
   stage.raw_index.load(std::memory_order_relaxed)+stage.raw_init.load(std::memory_order_relaxed)+
   stage.raw_decode.load(std::memory_order_relaxed)+stage.raw_skin.load(std::memory_order_relaxed)+
   stage.raw_mismatch.load(std::memory_order_relaxed);
  add_ns(stage.raw_total,total0,total);
  return true;
 }
};
}
