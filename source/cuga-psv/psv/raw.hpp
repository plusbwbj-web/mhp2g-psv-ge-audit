#pragma once
#include "gpu/triangle_indices.hpp"
#include <cmath>
#include <cstring>
namespace cugapsv {
using namespace mhp2g::gpu;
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
 unsigned calls=0,weighted=0,indices=0,mismatch=0;
 bool translate(const DrawCall& d){
  if(!d.raw_vertices||!d.raw_count||!d.raw_stride)return false;
  const unsigned type=d.vertex_type,uv=type&3,p=(type>>7)&3,w=(type>>9)&3,n=((type>>14)&7)+1;
  auto f=vertex_format(type);
  if(!p||f.stride!=d.raw_stride||f.position_offset+3*width(p)>f.stride||
    (uv&&f.texcoord_offset+2*width(uv)>f.stride)||(w&&(!d.bone_matrices||f.weight_offset+n*width(w)>f.stride)))return false;
  if(!triangle_indices(d.primitive,d.indices.empty()?d.raw_count:d.indices.size(),d.indices,d.raw_count,elements))return false;
  ++calls;weighted+=bool(w);indices+=elements.size();
  vertices.resize(d.raw_count);
  for(unsigned i=0;i<d.raw_count;++i){
   auto src=d.raw_vertices+i*f.stride;
   auto& v=vertices[i];v=Vertex{};
   for(unsigned j=0;j<3;++j)v.position[j]=component(src+f.position_offset+j*width(p),p,true);
   if(uv)for(unsigned j=0;j<2;++j)v.texcoord[j]=component(src+f.texcoord_offset+j*width(uv),uv,false);
   if(w){
    auto pos=v.position;v.position={0,0,0,1};
    for(unsigned b=0;b<n;++b){
     float a=component(src+f.weight_offset+b*width(w),w,false);
     if(a==0)continue;
     auto m=d.bone_matrices+12*b;
     for(unsigned j=0;j<3;++j)v.position[j]+=a*(pos[0]*m[j]+pos[1]*m[3+j]+pos[2]*m[6+j]+m[9+j]);
    }
   }
   if(i<d.vertices.size()&&(d.vertices[i].position!=v.position||d.vertices[i].texcoord!=v.texcoord))++mismatch;
  }
  return true;
 }
};
}
