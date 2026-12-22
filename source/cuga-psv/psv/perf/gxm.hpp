#pragma once
#include "raw.hpp"
#include "projection.hpp"
#include <array>
#ifdef __vita__
#include <vita2d.h>
extern "C" {
extern SceGxmVertexProgram* _vita2d_textureVertexProgram;
extern SceGxmFragmentProgram* _vita2d_textureFragmentProgram;
extern const SceGxmProgramParameter* _vita2d_textureWvpParam;
extern float _vita2d_ortho_matrix[16];
}
#endif
namespace cugapsv {
using Mat=std::array<float,16>;
inline Mat multiply(const Mat& a,const Mat& b){
 Mat out{};
 for(unsigned col=0;col<4;col++)for(unsigned row=0;row<4;row++)
  for(unsigned k=0;k<4;k++)out[4*col+row]+=a[4*k+row]*b[4*col+k];
 return out;
}
struct Key {
 void* texture;
 Mat transform;
 unsigned function;
 bool test,write,blend;
 bool operator==(const Key&)const=default;
};
struct Attribute {float x,y,z,u,v;};
struct IndexBatch {
 Key key{};
 RawStream raw;
 std::vector<Attribute> buffer;
 std::vector<unsigned short> index,remap;
 unsigned submits=0,draws=0;
 std::vector<Vertex> clipped;
 bool boundary=false;
 // Keep GE's clip volume separate from the final vita2d depth mapping.
 // AABB support test, conservative for long strips. Defer only safe boxes.
 // Page-local transform compiler. Never retains geometry or borrowed guest memory.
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
 static bool safe(const DrawCall& d,const RawStream& r,const Mat& m){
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
 static Mat screenScale(const DrawCall& d){
  const auto& v=d.viewport;
  Mat s{};s[0]=2*v.x_scale;s[5]=2*v.y_scale;s[10]=v.z_scale*(.48f/65535.f);
  s[12]=2*(v.x_offset-v.offset_x);s[13]=2*(v.y_offset-v.offset_y);
  s[14]=v.z_offset*(.48f/65535.f);s[15]=1;
  return s;
 }
 template<class Emit>bool flush(Emit emit){
  if(index.empty())return true;
  bool ok=emit(key,buffer,index);index.clear();buffer.clear();++submits;return ok;
 }
 template<class Emit>bool append(const DrawCall& d,void* texture,Emit emit){
  StageAccumulator append_total(stage.append_total);
  if(!raw.translate(d))return false;
  { StageAccumulator prepare_t(stage.prepare); prepare(d); }
  Key next{texture,mapped,d.depth.function,d.depth.test_enabled,d.depth.write_enabled,d.blend.enabled};
  bool is_safe;
  { StageAccumulator safe_t(stage.safe); is_safe=safe(d,raw,clip); }
  boundary=!is_safe;
  if(boundary){
   {
    StageAccumulator boundary_t(stage.boundary);
    DrawCall tmp=d;
    tmp.vertices.swap(raw.vertices);
    if(raw.gather)tmp.indices=raw.source;
    bool ok=game_projection::convert(tmp,clipped);
    tmp.vertices.swap(raw.vertices);
    if(!ok||!d.texture.width||!d.texture.height)return false;
    next.transform={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    ++draws;
   }
   if(clipped.empty())return true;
   if(!(key==next)||index.size()+clipped.size()>8192||buffer.size()+clipped.size()>65535){
    StageAccumulator flush_t(stage.flush);
    if(!flush(emit))return false;
   }
   key=next;
   {
    StageAccumulator pack_t(stage.pack);
    for(const auto& v:clipped){
     const auto& a=v.position;
     index.push_back(static_cast<unsigned short>(buffer.size()));
     buffer.push_back({2*a[0],2*a[1],a[2]*(.48f/65535.f),v.texcoord[0]/d.texture.width,v.texcoord[1]/d.texture.height});
    }
   }
   return true;
  }
  if(!(key==next)||index.size()+raw.elements.size()>8192||buffer.size()+d.raw_count>65535){
   StageAccumulator flush_t(stage.flush);
   if(!flush(emit))return false;
  }
  key=next;++draws;
  {
   StageAccumulator pack_t(stage.pack);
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
  }
  return true;
 }
};
#ifdef __vita__
// Owner thread only. Use vita2d's patched programs without changing its ortho matrix.
inline bool issue(const Key& k,const std::vector<Attribute>& v,const std::vector<unsigned short>& i){
 auto* ctx=vita2d_get_context();
 if(!ctx||!k.texture||sizeof(Attribute)*v.size()+2*i.size()+64>vita2d_pool_free_space())return false;
 auto* a=vita2d_pool_memalign(sizeof(Attribute)*v.size(),16);
 auto* b=vita2d_pool_memalign(2*i.size(),16);
 if(!a||!b)return false;
 std::memcpy(a,v.data(),sizeof(Attribute)*v.size());std::memcpy(b,i.data(),2*i.size());
 sceGxmSetVertexProgram(ctx,_vita2d_textureVertexProgram);
 sceGxmSetFragmentProgram(ctx,_vita2d_textureFragmentProgram);
 Mat ortho;std::memcpy(ortho.data(),_vita2d_ortho_matrix,sizeof(ortho));
 auto clip=multiply(ortho,k.transform);
 void* u=nullptr;
 return sceGxmReserveVertexDefaultUniformBuffer(ctx,&u)>=0 &&
  sceGxmSetUniformDataF(u,_vita2d_textureWvpParam,0,16,clip.data())>=0 &&
  sceGxmSetFragmentTexture(ctx,0,&static_cast<vita2d_texture*>(k.texture)->gxm_tex)>=0 &&
  sceGxmSetVertexStream(ctx,0,a)>=0 &&
  sceGxmDraw(ctx,SCE_GXM_PRIMITIVE_TRIANGLES,SCE_GXM_INDEX_FORMAT_U16,b,i.size())>=0;
}
#endif
}
