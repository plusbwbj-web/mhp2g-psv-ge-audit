#pragma once
#include "gpu/ge_state.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif

// Convert GE object positions to screen-space vertices for the fixed-function
// vita2d adapter. Subdivide inclined triangles for bounded UV error.
namespace game_projection {
using V=std::array<float,4>;
using M=std::array<float,16>;
using namespace mhp2g::gpu;
inline V apply(const M& m,const V& v) {
    // One SIMD lane per output, same four additions in the same order.
    // memcpy avoids alignment and aliasing assumptions about std::array.
#if defined(__ARM_NEON)
    float32x4_t sum=vdupq_n_f32(0.f);
    sum=vmlaq_n_f32(sum,vld1q_f32(m.data()),v[0]);
    sum=vmlaq_n_f32(sum,vld1q_f32(m.data()+4),v[1]);
    sum=vmlaq_n_f32(sum,vld1q_f32(m.data()+8),v[2]);
    sum=vmlaq_n_f32(sum,vld1q_f32(m.data()+12),v[3]);
    V out;
    vst1q_f32(out.data(),sum);
#elif defined(__SSE2__)
    using Lanes = float __attribute__((vector_size(16)));
    Lanes sum{};
    auto column=[&](unsigned n){
        Lanes col;
        __builtin_memcpy(&col,m.data()+4*n,sizeof col);
        return col;
    };
    sum+=column(0)*v[0];
    sum+=column(1)*v[1];
    sum+=column(2)*v[2];
    sum+=column(3)*v[3];
    V out;
    __builtin_memcpy(out.data(),&sum,sizeof sum);
#else
    V out{};
    // Keep the four accumulations in the original order for each lane.
    for(int i=0;i<4;i++){
        out[i]+=m[i]*v[0];
        out[i]+=m[4+i]*v[1];
        out[i]+=m[8+i]*v[2];
        out[i]+=m[12+i]*v[3];
    }
#endif
    return out;
}
// Keep intermediate vectors in SIMD registers between the three matrices.
#if defined(__ARM_NEON)
inline float32x4_t apply_lanes(const M& m,float32x4_t x){
    auto lo=vget_low_f32(x), hi=vget_high_f32(x);
    auto sum=vdupq_n_f32(0.f);
    sum=vmlaq_lane_f32(sum,vld1q_f32(m.data()),lo,0);
    sum=vmlaq_lane_f32(sum,vld1q_f32(m.data()+4),lo,1);
    sum=vmlaq_lane_f32(sum,vld1q_f32(m.data()+8),hi,0);
    return vmlaq_lane_f32(sum,vld1q_f32(m.data()+12),hi,1);
}
#endif
struct H { V p; float u,v; };
using Poly=std::array<H,12>;
inline H half(const H& a,const H& b) {
    H m{};
    for(int i=0;i<4;i++)m.p[i]=(a.p[i]+b.p[i])*.5f;
    m.u=(a.u+b.u)*.5f;m.v=(a.v+b.v)*.5f;
    return m;
}
inline Vertex screen_vertex(const DrawCall& d,const H& h){
    const auto& vp=d.viewport;
    auto& p=h.p;
    Vertex v{};
    v.position={vp.x_offset-vp.offset_x+vp.x_scale*p[0]/p[3],
                vp.y_offset-vp.offset_y+vp.y_scale*p[1]/p[3],
                std::clamp(vp.z_offset+vp.z_scale*p[2]/p[3],0.f,65535.f),1};
    // Object UVs are normalized. Through-mode bypasses this projection.
    const auto& t=d.texture;
    v.texcoord={(h.u*t.scale_u+t.offset_u)*t.width,
                (h.v*t.scale_v+t.offset_v)*t.height};
    return v;
}
inline bool emit(const DrawCall& d,std::vector<Vertex>& out,const H& a,const H& b,const H& c,int level=0){
    float lo=std::min({a.p[3],b.p[3],c.p[3]}), hi=std::max({a.p[3],b.p[3],c.p[3]});
    if(!(lo>1.e-6f))return false;
    if(d.primitive==PrimitiveType::Triangles && level<2){
        float du=(std::max({a.u,b.u,c.u})-std::min({a.u,b.u,c.u}))*d.texture.width;
        float dv=(std::max({a.v,b.v,c.v})-std::min({a.v,b.v,c.v}))*d.texture.height;
        // Screen and perspective interpolation differ by cov(U,1/W)/mean(1/W).
        // Bound covariance by the product of the two ranges divided by four.
        if(std::max(du,dv)*(hi-lo)>4.f*lo){
    
            H ab=half(a,b),bc=half(b,c),ca=half(c,a);
            return emit(d,out,a,ab,ca,level+1)&&emit(d,out,ab,b,bc,level+1)&&
                   emit(d,out,ca,bc,c,level+1)&&emit(d,out,ab,bc,ca,level+1);
        }
    }
    if(out.size()+3>12288)return false;
    for(const H* ptr:{&a,&b,&c})out.push_back(screen_vertex(d,*ptr));
    return true;
}
inline bool convert(const DrawCall& d,std::vector<Vertex>& out) {
    out.clear();
    size_t count=d.indices.empty()?d.vertices.size():d.indices.size();
    const bool strip=d.primitive==PrimitiveType::TriangleStrip,fan=d.primitive==PrimitiveType::TriangleFan;
    if(!strip&&!fan&&count%3)return false;
    // Consecutive strip triangles share two stream positions. Cache only
    // within this draw, before clipping can modify the triangle.
    H recent[3]{};
    bool previous_inside_strip=false;
    for(size_t i=0;i+2<count;i+=(strip||fan)?1:3){
        // Only the first n entries are initialized. Ping-pong pointers
        // so the common fully inside case never clears two polygons.
        Poly first,second;
        H* a=first.data();
        H* b=second.data();
        int n=3;
        for(int j=0;j<3;j++){
            size_t at=i+j;
            if(strip&&(i&1)&&j<2)at=i+1-j;
            if(fan&&j==0)at=0;
            if(strip && i && at<i+2){a[j]=recent[at%3];continue;}
            size_t idx=d.indices.empty()?at:d.indices[at];
            if(idx>=d.vertices.size())return false;
            const auto& v=d.vertices[idx];
#if defined(__ARM_NEON)
            auto world=apply_lanes(d.world,vld1q_f32(v.position.data()));
            auto view=apply_lanes(d.view,world);
            V pos;
            vst1q_f32(pos.data(),apply_lanes(d.projection,view));
#else
            V world=game_projection::apply(d.world,v.position);
            V view=game_projection::apply(d.view,world);
            V pos=game_projection::apply(d.projection,view);
#endif
            for(float f:pos)if(!std::isfinite(f))return false;
            a[j]={pos,v.texcoord[0],v.texcoord[1]};
            if(strip)recent[at%3]=a[j];
        }
        bool inside=true;
        for(int j=previous_inside_strip?2:0;j<3;j++){
            const auto& p=a[j].p;
            inside &= std::abs(p[0])<=p[3] && std::abs(p[1])<=p[3] && std::abs(p[2])<=p[3];
        }
        if(inside){
            if(previous_inside_strip){
                // Prior unclipped strip triangle emitted exactly three vertices.
                // Odd triangles share prior slots 2,1; even ones share 0,2.
                const size_t base=out.size()-3;
                if(out.size()+3>12288 || !(a[2].p[3]>1.e-6f))return false;
                out.push_back(out[base+((i&1)?2:0)]);
                out.push_back(out[base+((i&1)?1:2)]);
                out.push_back(screen_vertex(d,a[2]));
            }else if(strip){
                // Strips never enter emit's recursive triangle subdivision.
                // All components are finite. Keep its W guard and output cap.
                if(!(a[0].p[3]>1.e-6f && a[1].p[3]>1.e-6f && a[2].p[3]>1.e-6f)
                    || out.size()+3>12288)return false;
                out.push_back(screen_vertex(d,a[0]));
                out.push_back(screen_vertex(d,a[1]));
                out.push_back(screen_vertex(d,a[2]));
            }else if(!emit(d,out,a[0],a[1],a[2]))return false;
            previous_inside_strip=strip;
            continue;
        }
        previous_inside_strip=false;

        // Clip before dividing by W, including triangles crossing the eye.
        for(int axis:{2,0,1})for(float sign:{1.f,-1.f}){
            if(!n)break;
            auto plane=[&](const H& q){return q.p[3]+sign*q.p[axis];};
            // Only test the current plane, in the original order, on
            // the current polygon. A point on the boundary stays inside.
            if(n==3){
                const float x0=plane(a[0]), x1=plane(a[1]), x2=plane(a[2]);
                if(x0>=0 && x1>=0 && x2>=0)continue;
                if(x0<0 && x1<0 && x2<0){n=0;break;}
            }
            int k=0;
            H x=a[n-1];float dx=plane(x);
            for(int j=0;j<n;j++){
                H y=a[j];float dy=plane(y);
                if((dx<0&&dy>0)||(dx>0&&dy<0)){
                    if(k>=int(second.size()))return false;
                    float f=dx/(dx-dy);
                    H& h=b[k++];
                    for(int l=0;l<4;l++)h.p[l]=x.p[l]+f*(y.p[l]-x.p[l]);
                    h.u=x.u+f*(y.u-x.u);h.v=x.v+f*(y.v-x.v);
                }
                if(dy>=0){if(k>=int(second.size()))return false;b[k++]=y;}
                x=y;dx=dy;
            }
            n=k;std::swap(a,b);
        }
        if(n<3)continue;
        for(int j=2;j<n;j++)if(!emit(d,out,a[0],a[j-1],a[j]))return false;
    }
    return true;
}
}

