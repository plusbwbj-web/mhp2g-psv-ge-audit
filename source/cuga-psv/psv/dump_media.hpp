#include "prior.hpp"
#include <chrono>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace std;
#include <bit>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <memory>
#include "depth_order.hpp"


#include "projection158.hpp"


namespace baseline {
using U=unsigned;
typedef int SceGxmDepthFunc;
enum{SCE_GXM_DEPTH_FUNC_NEVER,SCE_GXM_DEPTH_FUNC_ALWAYS,SCE_GXM_DEPTH_FUNC_EQUAL,SCE_GXM_DEPTH_FUNC_NOT_EQUAL,SCE_GXM_DEPTH_FUNC_LESS,SCE_GXM_DEPTH_FUNC_LESS_EQUAL,SCE_GXM_DEPTH_FUNC_GREATER,SCE_GXM_DEPTH_FUNC_GREATER_EQUAL};
enum{SCE_GXM_DEPTH_WRITE_DISABLED,SCE_GXM_DEPTH_WRITE_ENABLED,SCE_GXM_PRIMITIVE_TRIANGLES,SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,SCE_GXM_TEXTURE_FILTER_POINT,SCE_GXM_TEXTURE_FILTER_LINEAR};
struct vita2d_texture_vertex{float x,y,z,u,v;};
struct vita2d_color_vertex{float x,y,z;U c;};
struct vita2d_texture{U w,h,filter;vector<U> pixels;};
auto vita2d_create_empty_texture(U w,U h){return new vita2d_texture{w,h,0,vector<U>(w*h)};}
void vita2d_free_texture(vita2d_texture*t){delete t;}
void* vita2d_texture_get_datap(vita2d_texture*t){return t->pixels.data();}
U vita2d_texture_get_stride(vita2d_texture*t){return t->w*4;}
void vita2d_texture_set_filters(vita2d_texture*t,U f,U){t->filter=f;}
int* vita2d_get_context(){return nullptr;}
U fn,wr,add,used,calls,verts,frame;
bool active,dump;
FILE* stream159=fopen("baseline.bin","wb");
long long now159(){return chrono::duration_cast<chrono::nanoseconds>(chrono::steady_clock::now().time_since_epoch()).count();}
long long proj,lookup,total;
struct Timer{long long &dest;long long start=now159();~Timer(){dest+=now159()-start;}};
void sceGxmSetFrontDepthFunc(int*,U f){fn=f;}
void sceGxmSetBackDepthFunc(int*,U f){if(fn!=f)abort();}
void sceGxmSetFrontDepthWriteEnable(int*,U w){wr=w;}
void sceGxmSetBackDepthWriteEnable(int*,U w){if(wr!=w)abort();}
void vita2d_set_blend_mode_add(U a){add=a;}
alignas(16) unsigned char pool[12<<20];
U vita2d_pool_free_space(){return sizeof(pool)-used;}
void* vita2d_pool_memalign(U n,U a){used=(used+a-1)&~(a-1);if(n>vita2d_pool_free_space())abort();used+=n;return pool+used-n;}
void vita2d_draw_array(int,void*,int){}
void vita2d_draw_array_textured(vita2d_texture*t,int,vita2d_texture_vertex*v,U n,U color){
 ++calls;verts+=n;
 if(!dump)return;
 uint64_t hash=1469598103934665603ull;
 for(U p:t->pixels)hash=(hash^p)*1099511628211ull;
 U state[]={frame,fn,wr,add,color,t->w,t->h,t->filter,U(hash),U(hash>>32)};
 fwrite(state,sizeof(state),1,stream159);fwrite(&n,4,1,stream159);fwrite(v,sizeof(*v),n,stream159);
}
void vita2d_start_drawing(){used=calls=verts=proj=lookup=total=0;}
void vita2d_clear_screen(){}
void vita2d_end_drawing(){}
void vita2d_swap_buffers(){}
void vita2d_wait_rendering_done(){}

using ::game_bridge::reverse_depth;



















namespace game_bridge {
using namespace mhp2g::gpu;
using U=std::uint32_t;
using TV=vita2d_texture_vertex;
inline void depth(SceGxmDepthFunc fn,bool write) {
    auto* ctx=vita2d_get_context();
    auto w=write?SCE_GXM_DEPTH_WRITE_ENABLED:SCE_GXM_DEPTH_WRITE_DISABLED;
    sceGxmSetFrontDepthFunc(ctx,fn); sceGxmSetBackDepthFunc(ctx,fn);
    sceGxmSetFrontDepthWriteEnable(ctx,w); sceGxmSetBackDepthWriteEnable(ctx,w);
}

// Clip affine screen-space triangles against GE's inclusive pixel rectangle.
// Four half-planes add at most four vertices to a triangle.
struct Polygon { TV v[8]; int n=0; };
inline bool clip(Polygon& p,bool y,float edge,bool low) {
    if(p.n<0 || p.n>8 || !std::isfinite(edge))return false;
    if(!p.n)return true;
    auto dist=[&](TV v){return ((y?v.y:v.x)-edge)*(low?1.f:-1.f);};
    Polygon out{};
    TV a=p.v[p.n-1]; float da=dist(a);
    for(int i=0;i<p.n;i++) {
        TV b=p.v[i]; float db=dist(b);
        if((da<0)!=(db<0)) {
            if(out.n>=8 || !std::isfinite(da-db))return false;
            float k=da/(da-db);
            out.v[out.n++]={a.x+(b.x-a.x)*k,a.y+(b.y-a.y)*k,a.z+(b.z-a.z)*k,
                            a.u+(b.u-a.u)*k,a.v+(b.v-a.v)*k};
        }
        if(db>=0){if(out.n>=8)return false;out.v[out.n++]=b;}
        a=b; da=db;
    }
    for(int i=0;i<out.n;++i){
        auto v=out.v[i];
        if(!std::isfinite(v.x+v.y+v.z+v.u+v.v))return false;
    }
    p=out;return true;
}

struct Renderer {
    const GuestMemory& mem;
    struct Slot {
        std::unique_ptr<vita2d_texture,decltype(&vita2d_free_texture)> gpu{nullptr,vita2d_free_texture};
        std::vector<unsigned char> bytes;
        unsigned width=0,height=0,stride=0;
        TextureFormat format{};
        unsigned long long last=0;
        bool valid=false;
        std::uint64_t key=0;
        std::uint32_t alpha_test=0;
    };
    std::array<Slot,4> cache{};
    std::vector<Slot> game_cache;
    // Index only: vector growth may relocate every Slot. Always validate the
    // current key, alpha test and dimensions, including after eviction.
    size_t recent_slot=0;
    Slot white_slot;
    std::vector<Vertex> expanded;
    vita2d_texture* tex=nullptr;
    unsigned long long epoch=0;
    unsigned hits=0,loads=0;
    std::vector<TV> batch;
    unsigned draws=0, submitted=0;
    bool good=true;
    // The regression tests use the strict profile of this backend. The game
    // boot enables this wider mode: 2D/menu draws commonly have depth testing
    // disabled and use depth functions other than LESS.
    bool permissive=false;
    explicit Renderer(const GuestMemory& m):mem(m){}
    bool upload(const TextureState& t) {
        // Bounded linear direct-colour surfaces. A full byte comparison also
        // detects writes to an existing surface at the same guest address.
        if(!t.enabled || !t.width || !t.height || t.width>256 || t.height>256 ||
           t.buffer_width<t.width || t.buffer_width>512 || unsigned(t.format)>3 ||
           t.swizzled)return false;
        const size_t bytes=size_t(t.buffer_width)*t.height*(t.format==TextureFormat::Rgba8888?4:2);
        const auto* src=mem.raw_pointer(t.address,bytes);
        if(!src)return false;
        Slot* victim=nullptr;
        for(auto& e:cache){
            if(e.valid && e.width==t.width && e.height==t.height && e.stride==t.buffer_width &&
               e.format==t.format && e.bytes.size()==bytes && !std::memcmp(src,e.bytes.data(),bytes)){
                ++hits;e.last=epoch;tex=e.gpu.get();return true;
            }
            if(e.last!=epoch&&(!victim||e.last<victim->last))victim=&e;
        }
        if(!victim)return false;
        auto& e=*victim;
        std::vector<U> rgba;
        if(!decode_texture(mem,t,rgba)||rgba.size()!=size_t(t.width)*t.height)return false;
        std::vector<unsigned char> copy(src,src+bytes);
        if(!e.gpu||e.width!=t.width||e.height!=t.height){
            auto* replacement=vita2d_create_empty_texture(t.width,t.height);
            if(!replacement)return false;
            e.gpu.reset(replacement);
            e.valid=false;
            e.width=t.width;e.height=t.height;
        }
        tex=e.gpu.get();
        auto* dst=static_cast<unsigned char*>(vita2d_texture_get_datap(tex));
        unsigned pitch=vita2d_texture_get_stride(tex);
        if(!dst||pitch<t.width*4)return false;
        for(unsigned y=0;y<t.height;y++)std::memcpy(dst+pitch*y,rgba.data()+t.width*y,t.width*4);
        vita2d_texture_set_filters(tex,SCE_GXM_TEXTURE_FILTER_POINT,SCE_GXM_TEXTURE_FILTER_POINT);
        e.bytes.swap(copy); e.stride=t.buffer_width;e.format=t.format;
        e.valid=true;e.last=epoch;++loads;
        return true;
    }
    bool ensure_white() {
        if (white_slot.gpu) return true;
        auto* texture = vita2d_create_empty_texture(1u, 1u);
        if (!texture) return false;
        auto* pixel = static_cast<U*>(vita2d_texture_get_datap(texture));
        if (!pixel) {
            vita2d_free_texture(texture);
            return false;
        }
        pixel[0] = 0xFFFFFFFFu;
        vita2d_texture_set_filters(texture, SCE_GXM_TEXTURE_FILTER_POINT, SCE_GXM_TEXTURE_FILTER_POINT);
        white_slot.gpu.reset(texture);
        white_slot.width = white_slot.height = 1u;
        white_slot.valid = true;
        return true;
    }
    // Full game texture path: all formats supported by bridge's decode_texture
    // (including CLUT and swizzled layouts) and a larger LRU cache.

    // Only consecutive draws within a single synchronous GE execution.
    // The guest cannot write between them except via a transfer callback.
    bool key_valid=false;
    TextureState keyed{};
    std::uint64_t saved_key=0;
    unsigned reused=0;
    void invalidate_key(){key_valid=false;}
    std::uint64_t list_key(const TextureState& t) {
        if(key_valid && t.address==keyed.address && t.width==keyed.width &&
           t.height==keyed.height && t.format==keyed.format &&
           t.buffer_width==keyed.buffer_width && t.swizzled==keyed.swizzled &&
           t.clut_address==keyed.clut_address && t.clut_format==keyed.clut_format){
            ++reused;
            return saved_key;
        }
        auto k=texture_key(mem,t);
        keyed=t;
        key_valid=true;
        return saved_key=k;
    }
    bool upload_game(const TextureState& t, const AlphaTestState& alpha_test) {
        if (!t.enabled || !t.width || !t.height) return false;
        std::uint32_t test = 0;
        if (alpha_test.enabled)
            test = (alpha_test.function & 0xffu) | ((alpha_test.reference & 0xffu) << 8u) |
                   ((alpha_test.mask & 0xffu) << 16u);
        const std::uint64_t key = list_key(t);
        auto hit = [&](size_t index) {
            auto& e=game_cache[index];
            if(!e.valid || e.key!=key || e.alpha_test!=test ||
               e.width!=t.width || e.height!=t.height)return false;
            e.last=epoch;
            tex=e.gpu.get();
            recent_slot=index;
            return true;
        };
        if(recent_slot<game_cache.size() && hit(recent_slot))return true;
        for(size_t index=0;index<game_cache.size();++index)
            if(hit(index))return true;
        std::vector<U> rgba;
        if (!decode_texture(mem, t, rgba) || rgba.size() != size_t(t.width) * t.height) return false;
        // The GE alpha test is not part of vita2d's fixed function pipeline.
        // Cuga's shader discards: 1 never, 2 equal, 3 not equal, 4 less,
        // 5 less/equal, 6 greater, 7 greater/equal, 0 always. The game's 2D/UI
        // draws use 7 with reference 128. Set rejected texels fully transparent
        // so the existing alpha blend removes them.
        if (alpha_test.enabled) {
            const unsigned reference = alpha_test.reference & 0xffu;
            for (U& pixel : rgba) {
                const unsigned value = (pixel >> 24u) & 0xffu;
                bool pass = true;
                switch (alpha_test.function & 0xffu) {
                case 1: pass = false; break;
                case 2: pass = value == reference; break;
                case 3: pass = value != reference; break;
                case 4: pass = value < reference; break;
                case 5: pass = value <= reference; break;
                case 6: pass = value > reference; break;
                case 7: pass = value >= reference; break;
                default: pass = true; break;
                }
                if (!pass) pixel = 0u;
            }
        }
        Slot* victim = nullptr;
        if (game_cache.size() < 80u) {
            game_cache.emplace_back();
            victim = &game_cache.back();
        } else {
            for (auto& e : game_cache) if (e.last!=epoch && (!victim || e.last < victim->last)) victim = &e;
        }
        if (!victim) return false;
        victim->valid=false;
        auto& e = *victim;
        if (!e.gpu || e.width != t.width || e.height != t.height) {
            auto* replacement = vita2d_create_empty_texture(t.width, t.height);
            if (!replacement) return false;
            e.gpu.reset(replacement);
            e.width = t.width;
            e.height = t.height;
            e.valid = false;
        }
        tex = e.gpu.get();
        auto* dst = static_cast<unsigned char*>(vita2d_texture_get_datap(tex));
        const unsigned pitch = vita2d_texture_get_stride(tex);
        if (!dst || pitch < t.width * 4u) return false;
        for (unsigned y = 0; y < t.height; ++y)
            std::memcpy(dst + pitch * y, rgba.data() + t.width * y, t.width * 4u);
        const bool linear = t.min_filter != 0u || t.mag_filter != 0u;
        vita2d_texture_set_filters(tex, linear ? SCE_GXM_TEXTURE_FILTER_LINEAR : SCE_GXM_TEXTURE_FILTER_POINT,
            linear ? SCE_GXM_TEXTURE_FILTER_LINEAR : SCE_GXM_TEXTURE_FILTER_POINT);
        recent_slot=size_t(victim-game_cache.data());
        e.key = key;
        e.alpha_test = test;
        e.format = t.format;
        e.stride = t.buffer_width;
        e.last = epoch;
        e.valid = true;
        ++loads;
        return true;
    }
    void set_depth(const DrawCall& d) {
        if (!permissive) {
            depth(SCE_GXM_DEPTH_FUNC_GREATER, d.depth.write_enabled);
            return;
        }
        set_game_depth(d.depth.test_enabled,d.depth.write_enabled,d.depth.function);
    }
    void set_game_depth(bool test,bool write,U code) {
        SceGxmDepthFunc function = SCE_GXM_DEPTH_FUNC_ALWAYS;
        if (test) {
            switch (reverse_depth(code)) {
            case 0: function = SCE_GXM_DEPTH_FUNC_NEVER; break;
            case 1: function = SCE_GXM_DEPTH_FUNC_ALWAYS; break;
            case 2: function = SCE_GXM_DEPTH_FUNC_EQUAL; break;
            case 3: function = SCE_GXM_DEPTH_FUNC_NOT_EQUAL; break;
            case 4: function = SCE_GXM_DEPTH_FUNC_LESS; break;
            case 5: function = SCE_GXM_DEPTH_FUNC_LESS_EQUAL; break;
            case 6: function = SCE_GXM_DEPTH_FUNC_GREATER; break;
            default: function = SCE_GXM_DEPTH_FUNC_GREATER_EQUAL; break;
            }
        }
        depth(function, test && write);
    }
    std::vector<Vertex> projected;
    bool draw(const DrawCall& d) {
        if (permissive) return draw_full(d);
        ++draws;
        if(d.primitive!=PrimitiveType::Triangles || (d.through && !d.indices.empty()) ||
           d.vertices.empty() || (d.through && d.vertices.size()%3) || !upload(d.texture) ||
           (!permissive && (!d.depth.test_enabled || d.depth.function!=4))) return false;
        const auto& s=d.viewport;
        float l=2*s.scissor_x1,r=2*std::min(480u,s.scissor_x2+1);
        float t=2*s.scissor_y1,b=2*std::min(272u,s.scissor_y2+1);
        if(l>=r||t>=b) return true;
        if(!d.through && !prior188::convert(d,projected)) return false;
        const auto& input=d.through?d.vertices:projected;
        batch.clear();
        for(size_t i=0;i<input.size();i+=3) {
            Polygon p{};
            bool inside=true;
            for(int j=0;j<3;j++) {
                const auto& v=input[i+j];
                auto a=v.position;
                TV q{2*a[0],2*a[1],a[2]*(.48f/65535.f),v.texcoord[0]/d.texture.width,v.texcoord[1]/d.texture.height};
                if(!std::isfinite(q.x+q.y+q.u+q.v+q.z)||q.z<0||q.z>.481f) return false;
                inside &= q.x>=l && q.x<=r && q.y>=t && q.y<=b;
                p.v[p.n++]=q;
            }
            if(!inside){if(!clip(p,false,l,true))return false;if(!clip(p,false,r,false))return false;if(!clip(p,true,t,true))return false;if(!clip(p,true,b,false))return false;}
            for(int j=2;j<p.n;j++) batch.insert(batch.end(),{p.v[0],p.v[j-1],p.v[j]});
        }
        if(batch.empty()) return true;
        size_t bytes=batch.size()*sizeof(TV);
        if(bytes+64>vita2d_pool_free_space()) return false;
        auto* gpu=static_cast<TV*>(vita2d_pool_memalign(bytes,16));
        if(!gpu) return false;
        std::memcpy(gpu,batch.data(),bytes);
        // vita2d's orthographic transform reverses GE's smaller-is-nearer Z.
        set_depth(d);
        vita2d_draw_array_textured(tex,SCE_GXM_PRIMITIVE_TRIANGLES,gpu,batch.size(),0xffffffff);
        submitted+=batch.size()/3;
        return true;
    }
    // Keep final, already clipped triangles in order. Texture slots touched
    // in this epoch are ineligible for eviction until end() has drained them.
    struct State {
        vita2d_texture* texture;
        U color;
        bool test,write,add;
        U function;
        bool operator==(const State&) const = default;
    };
    State pending_state{};
    std::vector<TV> pending;
    bool submit(const State& state, const std::vector<TV>& vertices) {
        const size_t bytes=vertices.size()*sizeof(TV);
        if(bytes+64>vita2d_pool_free_space())return false;
        auto* gpu=static_cast<TV*>(vita2d_pool_memalign(bytes,16));
        if(!gpu)return false;
        std::memcpy(gpu,vertices.data(),bytes);
        set_game_depth(state.test,state.write,state.function);
        if(state.add)vita2d_set_blend_mode_add(1);
        vita2d_draw_array_textured(state.texture,SCE_GXM_PRIMITIVE_TRIANGLES,gpu,vertices.size(),state.color);
        if(state.add)vita2d_set_blend_mode_add(0);
        ++submissions;
        return true;
    }
    unsigned submissions=0;
    bool drain() {
        if(pending.empty())return true;
        bool ok=submit(pending_state,pending);
        pending.clear();
        return ok;
    }
    bool draw_full(const DrawCall& d) {
        ++draws;
        if (d.vertices.empty()) return false;
        if (d.primitive != PrimitiveType::Triangles && d.primitive != PrimitiveType::TriangleStrip &&
            d.primitive != PrimitiveType::TriangleFan && d.primitive != PrimitiveType::Sprites) return false;
        if (d.texture.enabled) {
            Timer timer159{lookup};
            if (!upload_game(d.texture, d.alpha_test)) return false;
        } else if (!ensure_white()) {
            return false;
        }
        const auto& s = d.viewport;
        const float l = 2 * s.scissor_x1, r = 2 * std::min(480u, s.scissor_x2 + 1);
        const float t = 2 * s.scissor_y1, b = 2 * std::min(272u, s.scissor_y2 + 1);
        if (l >= r || t >= b) return true;
        if (!d.through){ Timer tick{proj}; if(!prior188::convert(d,projected))return false;}
        const auto& source = d.through ? d.vertices : projected;
        const std::size_t count = !d.through || d.indices.empty() ? source.size() : d.indices.size();
        if (!d.through && !count) return true;
        if (count < 2u) return false;
        const auto vertex_at = [&](std::size_t i) -> const Vertex* {
            const std::size_t index = !d.through || d.indices.empty() ? i : d.indices[i];
            if (index >= source.size()) return nullptr;
            return &source[index];
        };
        expanded.clear();
        if (d.through) switch (d.primitive) {
        case PrimitiveType::Triangles:
            for (std::size_t i = 0; i + 2u < count; i += 3u) {
                const Vertex* a = vertex_at(i);
                const Vertex* b = vertex_at(i + 1u);
                const Vertex* c = vertex_at(i + 2u);
                if (!a || !b || !c) return false;
                expanded.push_back(*a); expanded.push_back(*b); expanded.push_back(*c);
            }
            break;
        case PrimitiveType::TriangleStrip:
            for (std::size_t i = 0; i + 2u < count; ++i) {
                const bool odd = (i & 1u) != 0u;
                const Vertex* a = vertex_at(i);
                const Vertex* b = vertex_at(odd ? i + 2u : i + 1u);
                const Vertex* c = vertex_at(odd ? i + 1u : i + 2u);
                if (!a || !b || !c) return false;
                expanded.push_back(*a); expanded.push_back(*b); expanded.push_back(*c);
            }
            break;
        case PrimitiveType::TriangleFan:
            for (std::size_t i = 1u; i + 1u < count; ++i) {
                const Vertex* a = vertex_at(0);
                const Vertex* b = vertex_at(i);
                const Vertex* c = vertex_at(i + 1u);
                if (!a || !b || !c) return false;
                expanded.push_back(*a); expanded.push_back(*b); expanded.push_back(*c);
            }
            break;
        case PrimitiveType::Sprites:
            for (std::size_t i = 0; i + 1u < count; i += 2u) {
                const Vertex* first = vertex_at(i);
                const Vertex* second = vertex_at(i + 1u);
                if (!first || !second) return false;
                Vertex a = *first;
                const Vertex& corner = *second;
                // The GE flat-shades sprites from their second vertex.
                a.position[2] = corner.position[2];
                a.color = corner.color;
                a.normal = corner.normal;
                // GE sprites may span multiple copies of a small tile. Split at
                // integral UV periods so linear GXM textures need only CLAMP.
                const auto &t = d.texture;
                for(int k=0;k<2;++k)
                    if(!std::isfinite(a.texcoord[k]) || !std::isfinite(corner.texcoord[k]))return false;
                const auto reps = [](float lo,float hi,unsigned size,unsigned clamp){
                    if(clamp || !size || lo!=0.f || hi<=float(size) || hi>float(size)*256.f) return 1u;
                    return unsigned(std::ceil(hi/float(size)));
                };
                const auto nx=reps(a.texcoord[0],corner.texcoord[0],t.width,t.wrap_s);
                const auto ny=reps(a.texcoord[1],corner.texcoord[1],t.height,t.wrap_t);
                const bool split=t.enabled && d.through && nx*ny>1 && nx*ny<=2048;
                // Bound total tiled expansion per draw, not just each sprite.
                if(expanded.size()+6u*(split?nx*ny:1u)>49152u)return false;
                if(split){
                    for(unsigned y=0;y<ny;++y)for(unsigned x=0;x<nx;++x){
                        Vertex tl=a,br=corner;
                        for(unsigned k=0;k<2;++k){
                            if((k?ny:nx)==1)continue;
                            const float step=float(k?t.height:t.width);
                            const float start=step*float(k?y:x);
                            const float end=std::min(start+step,corner.texcoord[k]);
                            const float scale=(corner.position[k]-a.position[k])/corner.texcoord[k];
                            tl.position[k]=a.position[k]+start*scale;
                            br.position[k]=a.position[k]+end*scale;
                            tl.texcoord[k]=0; br.texcoord[k]=end-start;
                        }
                        Vertex tr=br,bl=tl;
                        tr.position[1]=tl.position[1];tr.texcoord[1]=tl.texcoord[1];
                        bl.position[1]=br.position[1];bl.texcoord[1]=br.texcoord[1];
                        expanded.insert(expanded.end(),{tl,tr,br,tl,br,bl});
                    }
                    continue;
                }
                Vertex top_right = corner;
                top_right.position[1] = a.position[1];
                top_right.texcoord[1] = a.texcoord[1];
                Vertex bottom_left = a;
                bottom_left.position[1] = corner.position[1];
                bottom_left.texcoord[1] = corner.texcoord[1];
                expanded.push_back(a); expanded.push_back(top_right); expanded.push_back(corner);
                expanded.push_back(a); expanded.push_back(corner); expanded.push_back(bottom_left);
            }
            break;
        default:
            return false;
        }
        // Projected geometry already consists of complete triangles.
        const auto& ready = d.through ? expanded : projected;
        if (ready.empty()) return false;
        vita2d_texture* draw_texture = nullptr;
        unsigned texture_width = 1u, texture_height = 1u;
        if (d.texture.enabled) {
            draw_texture = tex;
            texture_width = d.texture.width;
            texture_height = d.texture.height;
        } else {
            draw_texture = white_slot.gpu.get();
        }
        if (!draw_texture) return false;
        const std::uint32_t draw_color = ready.front().color;
        batch.clear();
        for (std::size_t i = 0; i < ready.size(); i += 3u) {
            Polygon p; // n defaults to zero. Only initialized vertices are read.
            bool inside = true;
            for (int j = 0; j < 3; ++j) {
                const auto& v = ready[i + j];
                const auto& a = v.position;
                TV q{2 * a[0], 2 * a[1], a[2] * (.48f / 65535.f), v.texcoord[0] / texture_width,
                    v.texcoord[1] / texture_height};
                if (!std::isfinite(q.x + q.y + q.u + q.v + q.z) || q.z < 0 || q.z > .481f) return false;
                inside &= q.x >= l && q.x <= r && q.y >= t && q.y <= b;
                p.v[p.n++] = q;
            }
            if (!inside) {
                if(!clip(p,false,l,true))return false; if(!clip(p,false,r,false))return false;
                if(!clip(p,true,t,true))return false; if(!clip(p,true,b,false))return false;
            }
            for (int j = 2; j < p.n; j++) {
                batch.push_back(p.v[0]);
                batch.push_back(p.v[j-1]);
                batch.push_back(p.v[j]);
            }
        }
        if (batch.empty()) return true;
        const bool add=d.blend.enabled&&d.blend.equation==0&&d.blend.source_factor==2&&d.blend.destination_factor==10&&(d.blend.fixed_destination&0xffffffu)==0xffffffu;
        const State next{draw_texture,draw_color,d.depth.test_enabled,d.depth.write_enabled,add,d.depth.function};
        constexpr size_t limit=768;
        const bool direct=d.through || d.clear_mode || add || batch.size()>limit;
        if(!pending.empty() && (direct || !(pending_state==next) || pending.size()+batch.size()>limit)){
            if(!drain())return false;
        }
        if(direct){
            if(!submit(next,batch))return false;
        }else{
            if((pending.size()+batch.size())*sizeof(TV)+64>vita2d_pool_free_space())return false;
            pending_state=next;
            pending.insert(pending.end(),batch.begin(),batch.end());
        }
        submitted += batch.size() / 3;
        return true;
    }
    bool begin(U background) {
        invalidate_key();reused=0;++epoch;draws=submitted=submissions=0;good=true;
        vita2d_start_drawing();depth(SCE_GXM_DEPTH_FUNC_ALWAYS,true);vita2d_clear_screen();
        auto* v=static_cast<vita2d_color_vertex*>(vita2d_pool_memalign(4*sizeof(vita2d_color_vertex),16));
        if(!v) return false;
        for(int i=0;i<4;i++) v[i]={float((i&1)*960),float((i>>1)*544),.99f,background};
        vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,v,4);
        return true;
    }
    void end() {
        if(!drain())good=false;
        depth(SCE_GXM_DEPTH_FUNC_ALWAYS,false);
        vita2d_end_drawing();vita2d_swap_buffers();vita2d_wait_rendering_done();
    }
};

} // namespace game_bridge

namespace vita_bridge{
struct Renderer:game_bridge::Renderer{
 using game_bridge::Renderer::Renderer;
 bool begin(U bg){
 ++frame;dump=std::getenv("FULL182")!=nullptr;
 active=true;
 return !active||game_bridge::Renderer::begin(bg);}
 bool draw(const mhp2g::gpu::DrawCall& d){
 if(!active)return true;
 Timer x{total};return game_bridge::Renderer::draw(d);}
 void end(){if(!active)return;
 {Timer x{total};game_bridge::Renderer::end();}
 fprintf(stderr,"baseline %u %u %u %u %u %lld %lld %lld %u %d\n",frame,draws,calls,verts,used,total,proj,lookup,loads,int(good));fflush(stream159);}
};
}
}
namespace candidate {
using U=unsigned;
typedef int SceGxmDepthFunc;
enum{SCE_GXM_DEPTH_FUNC_NEVER,SCE_GXM_DEPTH_FUNC_ALWAYS,SCE_GXM_DEPTH_FUNC_EQUAL,SCE_GXM_DEPTH_FUNC_NOT_EQUAL,SCE_GXM_DEPTH_FUNC_LESS,SCE_GXM_DEPTH_FUNC_LESS_EQUAL,SCE_GXM_DEPTH_FUNC_GREATER,SCE_GXM_DEPTH_FUNC_GREATER_EQUAL};
enum{SCE_GXM_DEPTH_WRITE_DISABLED,SCE_GXM_DEPTH_WRITE_ENABLED,SCE_GXM_PRIMITIVE_TRIANGLES,SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,SCE_GXM_TEXTURE_FILTER_POINT,SCE_GXM_TEXTURE_FILTER_LINEAR};
struct vita2d_texture_vertex{float x,y,z,u,v;};
struct vita2d_color_vertex{float x,y,z;U c;};
struct vita2d_texture{U w,h,filter;vector<U> pixels;};
auto vita2d_create_empty_texture(U w,U h){return new vita2d_texture{w,h,0,vector<U>(w*h)};}
void vita2d_free_texture(vita2d_texture*t){delete t;}
void* vita2d_texture_get_datap(vita2d_texture*t){return t->pixels.data();}
U vita2d_texture_get_stride(vita2d_texture*t){return t->w*4;}
void vita2d_texture_set_filters(vita2d_texture*t,U f,U){t->filter=f;}
int* vita2d_get_context(){return nullptr;}
U fn,wr,add,used,calls,verts,frame;
bool active,dump;
FILE* stream159=fopen("candidate.bin","wb");
long long now159(){return chrono::duration_cast<chrono::nanoseconds>(chrono::steady_clock::now().time_since_epoch()).count();}
long long proj,lookup,total;
struct Timer{long long &dest;long long start=now159();~Timer(){dest+=now159()-start;}};
void sceGxmSetFrontDepthFunc(int*,U f){fn=f;}
void sceGxmSetBackDepthFunc(int*,U f){if(fn!=f)abort();}
void sceGxmSetFrontDepthWriteEnable(int*,U w){wr=w;}
void sceGxmSetBackDepthWriteEnable(int*,U w){if(wr!=w)abort();}
void vita2d_set_blend_mode_add(U a){add=a;}
alignas(16) unsigned char pool[12<<20];
U vita2d_pool_free_space(){return sizeof(pool)-used;}
void* vita2d_pool_memalign(U n,U a){used=(used+a-1)&~(a-1);if(n>vita2d_pool_free_space())abort();used+=n;return pool+used-n;}
void vita2d_draw_array(int,void*,int){}
void vita2d_draw_array_textured(vita2d_texture*t,int,vita2d_texture_vertex*v,U n,U color){
 ++calls;verts+=n;
 if(!dump)return;
 uint64_t hash=1469598103934665603ull;
 for(U p:t->pixels)hash=(hash^p)*1099511628211ull;
 U state[]={frame,fn,wr,add,color,t->w,t->h,t->filter,U(hash),U(hash>>32)};
 fwrite(state,sizeof(state),1,stream159);fwrite(&n,4,1,stream159);fwrite(v,sizeof(*v),n,stream159);
}
static bool busy=false;
void vita2d_start_drawing(){if(busy)abort();used=calls=verts=proj=lookup=total=0;}
void vita2d_clear_screen(){}
void vita2d_end_drawing(){}
void vita2d_swap_buffers(){if(busy)abort();busy=true;}
void vita2d_wait_rendering_done(){if(!busy)abort();busy=false;}

using ::game_bridge::reverse_depth;



















namespace game_bridge {
using namespace mhp2g::gpu;
using U=std::uint32_t;
using TV=vita2d_texture_vertex;
inline void depth(SceGxmDepthFunc fn,bool write) {
    auto* ctx=vita2d_get_context();
    auto w=write?SCE_GXM_DEPTH_WRITE_ENABLED:SCE_GXM_DEPTH_WRITE_DISABLED;
    sceGxmSetFrontDepthFunc(ctx,fn); sceGxmSetBackDepthFunc(ctx,fn);
    sceGxmSetFrontDepthWriteEnable(ctx,w); sceGxmSetBackDepthWriteEnable(ctx,w);
}

// Clip affine screen-space triangles against GE's inclusive pixel rectangle.
// Four half-planes add at most four vertices to a triangle.
struct Polygon { TV v[8]; int n=0; };
inline bool clip(Polygon& p,bool y,float edge,bool low) {
    if(p.n<0 || p.n>8 || !std::isfinite(edge))return false;
    if(!p.n)return true;
    auto dist=[&](TV v){return ((y?v.y:v.x)-edge)*(low?1.f:-1.f);};
    Polygon out{};
    TV a=p.v[p.n-1]; float da=dist(a);
    for(int i=0;i<p.n;i++) {
        TV b=p.v[i]; float db=dist(b);
        if((da<0)!=(db<0)) {
            if(out.n>=8 || !std::isfinite(da-db))return false;
            float k=da/(da-db);
            out.v[out.n++]={a.x+(b.x-a.x)*k,a.y+(b.y-a.y)*k,a.z+(b.z-a.z)*k,
                            a.u+(b.u-a.u)*k,a.v+(b.v-a.v)*k};
        }
        if(db>=0){if(out.n>=8)return false;out.v[out.n++]=b;}
        a=b; da=db;
    }
    for(int i=0;i<out.n;++i){
        auto v=out.v[i];
        if(!std::isfinite(v.x+v.y+v.z+v.u+v.v))return false;
    }
    p=out;return true;
}

struct Renderer {
    const GuestMemory& mem;
    struct Slot {
        std::unique_ptr<vita2d_texture,decltype(&vita2d_free_texture)> gpu{nullptr,vita2d_free_texture};
        std::vector<unsigned char> bytes;
        unsigned width=0,height=0,stride=0;
        TextureFormat format{};
        unsigned long long last=0;
        bool valid=false;
        std::uint64_t key=0;
        std::uint32_t alpha_test=0;
    };
    std::array<Slot,4> cache{};
    std::vector<Slot> game_cache;
    // Index only: vector growth may relocate every Slot. Always validate the
    // current key, alpha test and dimensions, including after eviction.
    size_t recent_slot=0;
    Slot white_slot;
    std::vector<Vertex> expanded;
    vita2d_texture* tex=nullptr;
    unsigned long long epoch=0;
    unsigned hits=0,loads=0;
    std::vector<TV> batch;
    unsigned draws=0, submitted=0;
    bool good=true;
    // The regression tests use the strict profile of this backend. The game
    // boot enables this wider mode: 2D/menu draws commonly have depth testing
    // disabled and use depth functions other than LESS.
    bool permissive=false;
    explicit Renderer(const GuestMemory& m):mem(m){}
    bool upload(const TextureState& t) {
        // Bounded linear direct-colour surfaces. A full byte comparison also
        // detects writes to an existing surface at the same guest address.
        if(!t.enabled || !t.width || !t.height || t.width>256 || t.height>256 ||
           t.buffer_width<t.width || t.buffer_width>512 || unsigned(t.format)>3 ||
           t.swizzled)return false;
        const size_t bytes=size_t(t.buffer_width)*t.height*(t.format==TextureFormat::Rgba8888?4:2);
        const auto* src=mem.raw_pointer(t.address,bytes);
        if(!src)return false;
        Slot* victim=nullptr;
        for(auto& e:cache){
            if(e.valid && e.width==t.width && e.height==t.height && e.stride==t.buffer_width &&
               e.format==t.format && e.bytes.size()==bytes && !std::memcmp(src,e.bytes.data(),bytes)){
                ++hits;e.last=epoch;tex=e.gpu.get();return true;
            }
            if(e.last!=epoch&&(!victim||e.last<victim->last))victim=&e;
        }
        if(!victim)return false;
        auto& e=*victim;
        std::vector<U> rgba;
        if(!decode_texture(mem,t,rgba)||rgba.size()!=size_t(t.width)*t.height)return false;
        std::vector<unsigned char> copy(src,src+bytes);
        if(!e.gpu||e.width!=t.width||e.height!=t.height){
            auto* replacement=vita2d_create_empty_texture(t.width,t.height);
            if(!replacement)return false;
            e.gpu.reset(replacement);
            e.valid=false;
            e.width=t.width;e.height=t.height;
        }
        tex=e.gpu.get();
        auto* dst=static_cast<unsigned char*>(vita2d_texture_get_datap(tex));
        unsigned pitch=vita2d_texture_get_stride(tex);
        if(!dst||pitch<t.width*4)return false;
        for(unsigned y=0;y<t.height;y++)std::memcpy(dst+pitch*y,rgba.data()+t.width*y,t.width*4);
        vita2d_texture_set_filters(tex,SCE_GXM_TEXTURE_FILTER_POINT,SCE_GXM_TEXTURE_FILTER_POINT);
        e.bytes.swap(copy); e.stride=t.buffer_width;e.format=t.format;
        e.valid=true;e.last=epoch;++loads;
        return true;
    }
    bool ensure_white() {
        if (white_slot.gpu) return true;
        auto* texture = vita2d_create_empty_texture(1u, 1u);
        if (!texture) return false;
        auto* pixel = static_cast<U*>(vita2d_texture_get_datap(texture));
        if (!pixel) {
            vita2d_free_texture(texture);
            return false;
        }
        pixel[0] = 0xFFFFFFFFu;
        vita2d_texture_set_filters(texture, SCE_GXM_TEXTURE_FILTER_POINT, SCE_GXM_TEXTURE_FILTER_POINT);
        white_slot.gpu.reset(texture);
        white_slot.width = white_slot.height = 1u;
        white_slot.valid = true;
        return true;
    }
    // Full game texture path: all formats supported by bridge's decode_texture
    // (including CLUT and swizzled layouts) and a larger LRU cache.

    // Only consecutive draws within a single synchronous GE execution.
    // The guest cannot write between them except via a transfer callback.
    bool key_valid=false;
    TextureState keyed{};
    std::uint64_t saved_key=0;
    unsigned reused=0;
    void invalidate_key(){key_valid=false;}
    std::uint64_t list_key(const TextureState& t) {
        if(key_valid && t.address==keyed.address && t.width==keyed.width &&
           t.height==keyed.height && t.format==keyed.format &&
           t.buffer_width==keyed.buffer_width && t.swizzled==keyed.swizzled &&
           t.clut_address==keyed.clut_address && t.clut_format==keyed.clut_format){
            ++reused;
            return saved_key;
        }
        auto k=texture_key(mem,t);
        keyed=t;
        key_valid=true;
        return saved_key=k;
    }
    bool upload_game(const TextureState& t, const AlphaTestState& alpha_test) {
        if (!t.enabled || !t.width || !t.height) return false;
        std::uint32_t test = 0;
        if (alpha_test.enabled)
            test = (alpha_test.function & 0xffu) | ((alpha_test.reference & 0xffu) << 8u) |
                   ((alpha_test.mask & 0xffu) << 16u);
        const std::uint64_t key = list_key(t);
        auto hit = [&](size_t index) {
            auto& e=game_cache[index];
            if(!e.valid || e.key!=key || e.alpha_test!=test ||
               e.width!=t.width || e.height!=t.height)return false;
            e.last=epoch;
            tex=e.gpu.get();
            recent_slot=index;
            return true;
        };
        if(recent_slot<game_cache.size() && hit(recent_slot))return true;
        for(size_t index=0;index<game_cache.size();++index)
            if(hit(index))return true;
        std::vector<U> rgba;
        if (!decode_texture(mem, t, rgba) || rgba.size() != size_t(t.width) * t.height) return false;
        // The GE alpha test is not part of vita2d's fixed function pipeline.
        // Cuga's shader discards: 1 never, 2 equal, 3 not equal, 4 less,
        // 5 less/equal, 6 greater, 7 greater/equal, 0 always. The game's 2D/UI
        // draws use 7 with reference 128. Set rejected texels fully transparent
        // so the existing alpha blend removes them.
        if (alpha_test.enabled) {
            const unsigned reference = alpha_test.reference & 0xffu;
            for (U& pixel : rgba) {
                const unsigned value = (pixel >> 24u) & 0xffu;
                bool pass = true;
                switch (alpha_test.function & 0xffu) {
                case 1: pass = false; break;
                case 2: pass = value == reference; break;
                case 3: pass = value != reference; break;
                case 4: pass = value < reference; break;
                case 5: pass = value <= reference; break;
                case 6: pass = value > reference; break;
                case 7: pass = value >= reference; break;
                default: pass = true; break;
                }
                if (!pass) pixel = 0u;
            }
        }
        Slot* victim = nullptr;
        if (game_cache.size() < 80u) {
            game_cache.emplace_back();
            victim = &game_cache.back();
        } else {
            for (auto& e : game_cache) if (e.last!=epoch && (!victim || e.last < victim->last)) victim = &e;
        }
        if (!victim) return false;
        victim->valid=false;
        auto& e = *victim;
        if (!e.gpu || e.width != t.width || e.height != t.height) {
            auto* replacement = vita2d_create_empty_texture(t.width, t.height);
            if (!replacement) return false;
            e.gpu.reset(replacement);
            e.width = t.width;
            e.height = t.height;
            e.valid = false;
        }
        tex = e.gpu.get();
        auto* dst = static_cast<unsigned char*>(vita2d_texture_get_datap(tex));
        const unsigned pitch = vita2d_texture_get_stride(tex);
        if (!dst || pitch < t.width * 4u) return false;
        for (unsigned y = 0; y < t.height; ++y)
            std::memcpy(dst + pitch * y, rgba.data() + t.width * y, t.width * 4u);
        const bool linear = t.min_filter != 0u || t.mag_filter != 0u;
        vita2d_texture_set_filters(tex, linear ? SCE_GXM_TEXTURE_FILTER_LINEAR : SCE_GXM_TEXTURE_FILTER_POINT,
            linear ? SCE_GXM_TEXTURE_FILTER_LINEAR : SCE_GXM_TEXTURE_FILTER_POINT);
        recent_slot=size_t(victim-game_cache.data());
        e.key = key;
        e.alpha_test = test;
        e.format = t.format;
        e.stride = t.buffer_width;
        e.last = epoch;
        e.valid = true;
        ++loads;
        return true;
    }
    void set_depth(const DrawCall& d) {
        if (!permissive) {
            depth(SCE_GXM_DEPTH_FUNC_GREATER, d.depth.write_enabled);
            return;
        }
        set_game_depth(d.depth.test_enabled,d.depth.write_enabled,d.depth.function);
    }
    void set_game_depth(bool test,bool write,U code) {
        SceGxmDepthFunc function = SCE_GXM_DEPTH_FUNC_ALWAYS;
        if (test) {
            switch (reverse_depth(code)) {
            case 0: function = SCE_GXM_DEPTH_FUNC_NEVER; break;
            case 1: function = SCE_GXM_DEPTH_FUNC_ALWAYS; break;
            case 2: function = SCE_GXM_DEPTH_FUNC_EQUAL; break;
            case 3: function = SCE_GXM_DEPTH_FUNC_NOT_EQUAL; break;
            case 4: function = SCE_GXM_DEPTH_FUNC_LESS; break;
            case 5: function = SCE_GXM_DEPTH_FUNC_LESS_EQUAL; break;
            case 6: function = SCE_GXM_DEPTH_FUNC_GREATER; break;
            default: function = SCE_GXM_DEPTH_FUNC_GREATER_EQUAL; break;
            }
        }
        depth(function, test && write);
    }
    std::vector<Vertex> projected;
    bool draw(const DrawCall& d) {
        if (permissive) return draw_full(d);
        ++draws;
        if(d.primitive!=PrimitiveType::Triangles || (d.through && !d.indices.empty()) ||
           d.vertices.empty() || (d.through && d.vertices.size()%3) || !upload(d.texture) ||
           (!permissive && (!d.depth.test_enabled || d.depth.function!=4))) return false;
        const auto& s=d.viewport;
        float l=2*s.scissor_x1,r=2*std::min(480u,s.scissor_x2+1);
        float t=2*s.scissor_y1,b=2*std::min(272u,s.scissor_y2+1);
        if(l>=r||t>=b) return true;
        if(!d.through && !game_projection::convert(d,projected)) return false;
        const auto& input=d.through?d.vertices:projected;
        batch.clear();
        for(size_t i=0;i<input.size();i+=3) {
            Polygon p{};
            bool inside=true;
            for(int j=0;j<3;j++) {
                const auto& v=input[i+j];
                auto a=v.position;
                TV q{2*a[0],2*a[1],a[2]*(.48f/65535.f),v.texcoord[0]/d.texture.width,v.texcoord[1]/d.texture.height};
                if(!std::isfinite(q.x+q.y+q.u+q.v+q.z)||q.z<0||q.z>.481f) return false;
                inside &= q.x>=l && q.x<=r && q.y>=t && q.y<=b;
                p.v[p.n++]=q;
            }
            if(!inside){if(!clip(p,false,l,true))return false;if(!clip(p,false,r,false))return false;if(!clip(p,true,t,true))return false;if(!clip(p,true,b,false))return false;}
            for(int j=2;j<p.n;j++) batch.insert(batch.end(),{p.v[0],p.v[j-1],p.v[j]});
        }
        if(batch.empty()) return true;
        size_t bytes=batch.size()*sizeof(TV);
        if(bytes+64>vita2d_pool_free_space()) return false;
        auto* gpu=static_cast<TV*>(vita2d_pool_memalign(bytes,16));
        if(!gpu) return false;
        std::memcpy(gpu,batch.data(),bytes);
        // vita2d's orthographic transform reverses GE's smaller-is-nearer Z.
        set_depth(d);
        vita2d_draw_array_textured(tex,SCE_GXM_PRIMITIVE_TRIANGLES,gpu,batch.size(),0xffffffff);
        submitted+=batch.size()/3;
        return true;
    }
    // Keep final, already clipped triangles in order. Texture slots touched
    // in this epoch are ineligible for eviction until end() has drained them.
    struct State {
        vita2d_texture* texture;
        U color;
        bool test,write,add;
        U function;
        bool operator==(const State&) const = default;
    };
    State pending_state{};
    std::vector<TV> pending;
    bool submit(const State& state, const std::vector<TV>& vertices) {
        const size_t bytes=vertices.size()*sizeof(TV);
        if(bytes+64>vita2d_pool_free_space())return false;
        auto* gpu=static_cast<TV*>(vita2d_pool_memalign(bytes,16));
        if(!gpu)return false;
        std::memcpy(gpu,vertices.data(),bytes);
        set_game_depth(state.test,state.write,state.function);
        if(state.add)vita2d_set_blend_mode_add(1);
        vita2d_draw_array_textured(state.texture,SCE_GXM_PRIMITIVE_TRIANGLES,gpu,vertices.size(),state.color);
        if(state.add)vita2d_set_blend_mode_add(0);
        ++submissions;
        return true;
    }
    unsigned submissions=0;
    bool drain() {
        if(pending.empty())return true;
        bool ok=submit(pending_state,pending);
        pending.clear();
        return ok;
    }
    bool draw_full(const DrawCall& d) {
        ++draws;
        if (d.vertices.empty()) return false;
        if (d.primitive != PrimitiveType::Triangles && d.primitive != PrimitiveType::TriangleStrip &&
            d.primitive != PrimitiveType::TriangleFan && d.primitive != PrimitiveType::Sprites) return false;
        if (d.texture.enabled) {
            Timer timer159{lookup};
            if (!upload_game(d.texture, d.alpha_test)) return false;
        } else if (!ensure_white()) {
            return false;
        }
        const auto& s = d.viewport;
        const float l = 2 * s.scissor_x1, r = 2 * std::min(480u, s.scissor_x2 + 1);
        const float t = 2 * s.scissor_y1, b = 2 * std::min(272u, s.scissor_y2 + 1);
        if (l >= r || t >= b) return true;
        if (!d.through){ Timer tick{proj}; if(!game_projection::convert(d,projected))return false;}
        const auto& source = d.through ? d.vertices : projected;
        const std::size_t count = !d.through || d.indices.empty() ? source.size() : d.indices.size();
        if (!d.through && !count) return true;
        if (count < 2u) return false;
        const auto vertex_at = [&](std::size_t i) -> const Vertex* {
            const std::size_t index = !d.through || d.indices.empty() ? i : d.indices[i];
            if (index >= source.size()) return nullptr;
            return &source[index];
        };
        expanded.clear();
        if (d.through) switch (d.primitive) {
        case PrimitiveType::Triangles:
            for (std::size_t i = 0; i + 2u < count; i += 3u) {
                const Vertex* a = vertex_at(i);
                const Vertex* b = vertex_at(i + 1u);
                const Vertex* c = vertex_at(i + 2u);
                if (!a || !b || !c) return false;
                expanded.push_back(*a); expanded.push_back(*b); expanded.push_back(*c);
            }
            break;
        case PrimitiveType::TriangleStrip:
            for (std::size_t i = 0; i + 2u < count; ++i) {
                const bool odd = (i & 1u) != 0u;
                const Vertex* a = vertex_at(i);
                const Vertex* b = vertex_at(odd ? i + 2u : i + 1u);
                const Vertex* c = vertex_at(odd ? i + 1u : i + 2u);
                if (!a || !b || !c) return false;
                expanded.push_back(*a); expanded.push_back(*b); expanded.push_back(*c);
            }
            break;
        case PrimitiveType::TriangleFan:
            for (std::size_t i = 1u; i + 1u < count; ++i) {
                const Vertex* a = vertex_at(0);
                const Vertex* b = vertex_at(i);
                const Vertex* c = vertex_at(i + 1u);
                if (!a || !b || !c) return false;
                expanded.push_back(*a); expanded.push_back(*b); expanded.push_back(*c);
            }
            break;
        case PrimitiveType::Sprites:
            for (std::size_t i = 0; i + 1u < count; i += 2u) {
                const Vertex* first = vertex_at(i);
                const Vertex* second = vertex_at(i + 1u);
                if (!first || !second) return false;
                Vertex a = *first;
                const Vertex& corner = *second;
                // The GE flat-shades sprites from their second vertex.
                a.position[2] = corner.position[2];
                a.color = corner.color;
                a.normal = corner.normal;
                // GE sprites may span multiple copies of a small tile. Split at
                // integral UV periods so linear GXM textures need only CLAMP.
                const auto &t = d.texture;
                for(int k=0;k<2;++k)
                    if(!std::isfinite(a.texcoord[k]) || !std::isfinite(corner.texcoord[k]))return false;
                const auto reps = [](float lo,float hi,unsigned size,unsigned clamp){
                    if(clamp || !size || lo!=0.f || hi<=float(size) || hi>float(size)*256.f) return 1u;
                    return unsigned(std::ceil(hi/float(size)));
                };
                const auto nx=reps(a.texcoord[0],corner.texcoord[0],t.width,t.wrap_s);
                const auto ny=reps(a.texcoord[1],corner.texcoord[1],t.height,t.wrap_t);
                const bool split=t.enabled && d.through && nx*ny>1 && nx*ny<=2048;
                // Bound total tiled expansion per draw, not just each sprite.
                if(expanded.size()+6u*(split?nx*ny:1u)>49152u)return false;
                if(split){
                    for(unsigned y=0;y<ny;++y)for(unsigned x=0;x<nx;++x){
                        Vertex tl=a,br=corner;
                        for(unsigned k=0;k<2;++k){
                            if((k?ny:nx)==1)continue;
                            const float step=float(k?t.height:t.width);
                            const float start=step*float(k?y:x);
                            const float end=std::min(start+step,corner.texcoord[k]);
                            const float scale=(corner.position[k]-a.position[k])/corner.texcoord[k];
                            tl.position[k]=a.position[k]+start*scale;
                            br.position[k]=a.position[k]+end*scale;
                            tl.texcoord[k]=0; br.texcoord[k]=end-start;
                        }
                        Vertex tr=br,bl=tl;
                        tr.position[1]=tl.position[1];tr.texcoord[1]=tl.texcoord[1];
                        bl.position[1]=br.position[1];bl.texcoord[1]=br.texcoord[1];
                        expanded.insert(expanded.end(),{tl,tr,br,tl,br,bl});
                    }
                    continue;
                }
                Vertex top_right = corner;
                top_right.position[1] = a.position[1];
                top_right.texcoord[1] = a.texcoord[1];
                Vertex bottom_left = a;
                bottom_left.position[1] = corner.position[1];
                bottom_left.texcoord[1] = corner.texcoord[1];
                expanded.push_back(a); expanded.push_back(top_right); expanded.push_back(corner);
                expanded.push_back(a); expanded.push_back(corner); expanded.push_back(bottom_left);
            }
            break;
        default:
            return false;
        }
        // Projected geometry already consists of complete triangles.
        const auto& ready = d.through ? expanded : projected;
        if (ready.empty()) return false;
        vita2d_texture* draw_texture = nullptr;
        unsigned texture_width = 1u, texture_height = 1u;
        if (d.texture.enabled) {
            draw_texture = tex;
            texture_width = d.texture.width;
            texture_height = d.texture.height;
        } else {
            draw_texture = white_slot.gpu.get();
        }
        if (!draw_texture) return false;
        const std::uint32_t draw_color = ready.front().color;
        batch.clear();
        for (std::size_t i = 0; i < ready.size(); i += 3u) {
            Polygon p; // n defaults to zero. Only initialized vertices are read.
            bool inside = true;
            for (int j = 0; j < 3; ++j) {
                const auto& v = ready[i + j];
                const auto& a = v.position;
                TV q{2 * a[0], 2 * a[1], a[2] * (.48f / 65535.f), v.texcoord[0] / texture_width,
                    v.texcoord[1] / texture_height};
                if (!std::isfinite(q.x + q.y + q.u + q.v + q.z) || q.z < 0 || q.z > .481f) return false;
                inside &= q.x >= l && q.x <= r && q.y >= t && q.y <= b;
                p.v[p.n++] = q;
            }
            if (!inside) {
                if(!clip(p,false,l,true))return false; if(!clip(p,false,r,false))return false;
                if(!clip(p,true,t,true))return false; if(!clip(p,true,b,false))return false;
            }
            for (int j = 2; j < p.n; j++) {
                batch.push_back(p.v[0]);
                batch.push_back(p.v[j-1]);
                batch.push_back(p.v[j]);
            }
        }
        if (batch.empty()) return true;
        const bool add=d.blend.enabled&&d.blend.equation==0&&d.blend.source_factor==2&&d.blend.destination_factor==10&&(d.blend.fixed_destination&0xffffffu)==0xffffffu;
        const State next{draw_texture,draw_color,d.depth.test_enabled,d.depth.write_enabled,add,d.depth.function};
        constexpr size_t limit=768;
        const bool direct=d.through || d.clear_mode || add || batch.size()>limit;
        if(!pending.empty() && (direct || !(pending_state==next) || pending.size()+batch.size()>limit)){
            if(!drain())return false;
        }
        if(direct){
            if(!submit(next,batch))return false;
        }else{
            if((pending.size()+batch.size())*sizeof(TV)+64>vita2d_pool_free_space())return false;
            pending_state=next;
            pending.insert(pending.end(),batch.begin(),batch.end());
        }
        submitted += batch.size() / 3;
        return true;
    }
    // One submitted frame at most. Finish before pool reuse, cache
    // eviction, framebuffer readback or destroying any renderer member.
    bool gpu_pending=false;
    void finish_gpu(){
        if(!gpu_pending)return;
        vita2d_wait_rendering_done();
        gpu_pending=false;
    }
    ~Renderer(){finish_gpu();}
    bool begin(U background) {
        finish_gpu();
        invalidate_key();reused=0;++epoch;draws=submitted=submissions=0;good=true;
        vita2d_start_drawing();depth(SCE_GXM_DEPTH_FUNC_ALWAYS,true);vita2d_clear_screen();
        auto* v=static_cast<vita2d_color_vertex*>(vita2d_pool_memalign(4*sizeof(vita2d_color_vertex),16));
        if(!v) return false;
        for(int i=0;i<4;i++) v[i]={float((i&1)*960),float((i>>1)*544),.99f,background};
        vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,v,4);
        return true;
    }
    void end() {
        if(!drain())good=false;
        depth(SCE_GXM_DEPTH_FUNC_ALWAYS,false);
        vita2d_end_drawing();vita2d_swap_buffers();gpu_pending=true;
    }
};

} // namespace game_bridge

namespace vita_bridge{
struct Renderer:game_bridge::Renderer{
 using game_bridge::Renderer::Renderer;
 bool begin(U bg){
 ++frame;dump=std::getenv("FULL182")!=nullptr;
 active=true;
 return !active||game_bridge::Renderer::begin(bg);}
 bool draw(const mhp2g::gpu::DrawCall& d){
 if(!active)return true;
 Timer x{total};return game_bridge::Renderer::draw(d);}
 void end(){if(!active)return;
 {Timer x{total};game_bridge::Renderer::end();}
 fprintf(stderr,"candidate %u %u %u %u %u %lld %lld %lld %u %d\n",frame,draws,calls,verts,used,total,proj,lookup,loads,int(good));fflush(stream159);}
};
}
}
namespace vita_bridge {
struct Renderer {
 cugapsv::RawStream raw;
 cugapsv::IndexBatch stream;

 cugapsv::OrderedLanes pipe;
 cugapsv::Pipeline one;
 std::deque<cugapsv::Packet> captured;
 uint64_t oneNs=0,twoNs=0,order=0;
 bool measure()const{
  auto f=baseline::frame;
  return (f>=1190&&f<=1260)||(f>=1340&&f<=1410)||(f>=1690&&f<=1900)||(f>=1980&&f<=1980);
 }

// PC-only B microbenchmark exporter. Format: BMD1, little-endian.
// Header: magic, uint32 count. Per packet: fixed DrawCall fields, raw bytes,
// 96 bone floats, texture token, index count + u16 indices.
static void dump_packets(const std::deque<cugapsv::Packet>& packets){
 FILE* f=fopen("b_frame.bin","wb");
 if(!f){fprintf(stderr,"dump: open failed\n");return;}
 const uint32_t magic=0x31444d42u; uint32_t n=(uint32_t)packets.size();
 fwrite(&magic,4,1,f); fwrite(&n,4,1,f);
 for(const auto& p:packets){
  const auto& c=p.call;
  fwrite(c.world.data(),sizeof(c.world),1,f);
  fwrite(c.view.data(),sizeof(c.view),1,f);
  fwrite(c.projection.data(),sizeof(c.projection),1,f);
  fwrite(&c.blend,sizeof(c.blend),1,f);
  fwrite(&c.depth,sizeof(c.depth),1,f);
  fwrite(&c.viewport,sizeof(c.viewport),1,f);
  uint32_t prim=(uint32_t)c.primitive, vt=(uint32_t)c.vertex_type;
  uint32_t stride=(uint32_t)c.raw_stride, count=(uint32_t)c.raw_count;
  fwrite(&prim,4,1,f); fwrite(&vt,4,1,f); fwrite(&stride,4,1,f); fwrite(&count,4,1,f);
  uint32_t raw=(uint32_t)p.bytes.size();
  fwrite(&raw,4,1,f); if(raw)fwrite(p.bytes.data(),1,raw,f);
  fwrite(p.bones.data(),4,p.bones.size(),f);
  uint64_t tex=(uint64_t)(uintptr_t)p.texture; fwrite(&tex,8,1,f);
  uint32_t ni=(uint32_t)c.indices.size();
  fwrite(&ni,4,1,f);
  if(ni)fwrite(c.indices.data(),2,ni,f);
 }
 fclose(f);
 fprintf(stderr,"dump: packets=%u file=b_frame.bin\n",n);
}
 void compare(){
  if(captured.empty())return;
  for(int rep=1;rep<=2;++rep){
  auto run=[&](auto& queue,uint64_t& dt){
   using C=std::chrono::steady_clock;
   uint64_t draws=0,elems=0,upload=0;cugapsv::timing={};
   auto count=[&](const auto&,const auto& v,const auto& idx){upload+=20*v.size()+2*idx.size()+64;draws++;elems+=idx.size();return true;};
   auto t=C::now();
   for(int r=0;r<rep;r++)for(auto& packet:captured)if(!queue.push(packet.call,packet.texture,count))std::abort();
   if(!queue.flush(count))std::abort();
   dt=std::chrono::duration_cast<std::chrono::nanoseconds>(C::now()-t).count();
   auto m=cugapsv::timing;
   fprintf(stderr,"cost %u %u %u %llu %llu %llu %llu %llu %llu %llu\n",baseline::frame,rep,(&dt==&oneNs)?1u:2u,
      (unsigned long long)dt,m.worker,m.wait,m.pages,(unsigned long long)draws,(unsigned long long)elems,(unsigned long long)upload);
 fprintf(stderr,"stage %u %u %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu\n",baseline::frame,rep,(unsigned long long)cugapsv::stage.raw_init.load(),(unsigned long long)cugapsv::stage.raw_decode.load(),(unsigned long long)cugapsv::stage.raw_skin.load(),(unsigned long long)cugapsv::stage.raw_index.load(),(unsigned long long)cugapsv::stage.raw_mismatch.load(),(unsigned long long)cugapsv::stage.raw_validate.load(),(unsigned long long)cugapsv::stage.raw_total.load(),(unsigned long long)cugapsv::stage.prepare.load(),(unsigned long long)cugapsv::stage.safe.load(),(unsigned long long)cugapsv::stage.boundary.load(),(unsigned long long)cugapsv::stage.pack.load(),(unsigned long long)cugapsv::stage.flush.load(),(unsigned long long)cugapsv::stage.append_total.load(),(unsigned long long)cugapsv::stage.page.load(),(unsigned long long)cugapsv::stage.pages.load(),(unsigned long long)(cugapsv::stage.raw_total.load() - cugapsv::stage.raw_init.load() - cugapsv::stage.raw_decode.load() - cugapsv::stage.raw_skin.load() - cugapsv::stage.raw_index.load() - cugapsv::stage.raw_mismatch.load() - cugapsv::stage.raw_validate.load()),(unsigned long long)(cugapsv::stage.append_total.load() - cugapsv::stage.raw_total.load() - cugapsv::stage.prepare.load() - cugapsv::stage.safe.load() - cugapsv::stage.boundary.load() - cugapsv::stage.pack.load() - cugapsv::stage.flush.load()));
   return std::tuple(draws,elems,upload);
  };
  auto a=[&]{return run(one,oneNs);};auto b=[&]{return run(pipe,twoNs);};
  auto k=(order/2+rep)%4;++order;
  if(k==0||k==3){auto u=a();auto v=b();if(u!=v)std::abort();}
  else{auto u=b();auto v=a();if(u!=v)std::abort();}
  }
  if(baseline::frame==1980)dump_packets(captured);
  captured.clear();
 }

 uint64_t serial=0,parallel=0;
 static void hash(uint64_t& h,const auto& k,const auto& v,const auto& i){
  auto bytes=[&](const auto& obj){auto b=(const unsigned char*)&obj;for(unsigned j=0;j<sizeof(obj);++j)h=(h^b[j])*1099511628211ull;};
  for(auto j:i){bytes(k.texture);bytes(k.function);bytes(k.blend);bytes(k.test);bytes(k.write);bytes(k.transform);bytes(v.at(j));}
 }
 bool gpu(const auto& k,const auto& v,const auto& i){hash(parallel,k,v,i);return true;}
 void join(){
   if(!pipe.flush([this](auto&...x){return gpu(x...);})){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
  compare();
 }
 unsigned boundaries=0,cut_refs=0,cut_out=0,empty_count=0;
 unsigned routed=0,weighted=0,submittedIndices=0,seen=0,clip=0;
 float worst=0,uv_error=0,z_error=0;
 bool issue(const cugapsv::Key& k,const auto& v,const auto& i){
    for(auto k:i)if(k>=v.size()){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
    hash(serial,k,v,i); submittedIndices+=i.size();return true;
 }
 void test(const mhp2g::gpu::DrawCall& d){
    auto emit=[this](const auto&...args){return issue(args...);};
    if(!cugapsv::IndexBatch::eligible(d)){
       join();if(!stream.flush(emit)){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
       return;
    }
    if(measure())captured.emplace_back().capture(d,reinterpret_cast<void*>(uintptr_t(d.texture.address)));
    if(!pipe.push(d,reinterpret_cast<void*>(uintptr_t(d.texture.address)),[this](auto&...x){return gpu(x...);})){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
    ++routed; weighted+=!!((d.vertex_type>>9)&3);
    // PC grouping by address only. Real GPU grouping uses resolved texture object.
    auto before=stream.draws;
    if(!stream.append(d,reinterpret_cast<void*>(uintptr_t(d.texture.address)),emit)||stream.draws!=before+1){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
    if(stream.boundary){
      ++boundaries;cut_refs+=stream.raw.elements.size();
      std::vector<mhp2g::gpu::Vertex> ref;
      if(!game_projection::convert(d,ref)||ref.size()!=stream.clipped.size()){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
      cut_out+=ref.size();empty_count+=ref.empty();
      for(unsigned j=0;j<ref.size();++j){
       auto& a=ref[j].position;
       cugapsv::Attribute expect{2*a[0],2*a[1],a[2]*(.48f/65535.f),ref[j].texcoord[0]/d.texture.width,ref[j].texcoord[1]/d.texture.height};
       auto& actual=stream.buffer.at(stream.buffer.size()-ref.size()+j);
       if(std::memcmp(&actual,&expect,sizeof(expect))){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
      }
      return;
    }
    for(auto k:stream.raw.elements){
       auto& v=stream.raw.gather?stream.raw.vertices.at(k):d.vertices.at(k);
       auto& q=stream.buffer.at(stream.remap.at(k));
       auto z=game_projection::apply(d.projection,game_projection::apply(d.view,game_projection::apply(d.world,v.position)));
       auto a=game_projection::apply(stream.key.transform,{q.x,q.y,q.z,1});
       ++seen;
       if(!(z[3]>1.e-6f)||std::abs(z[0])>z[3]||std::abs(z[1])>z[3]||std::abs(z[2])>z[3]){++clip;continue;}
       if(!(a[3]>0)){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
       auto sv=game_projection::screen_vertex(d,{z,v.texcoord[0],v.texcoord[1]});
       for(int j=0;j<2;j++){
         worst=std::max(worst,std::abs(2*sv.position[j]-a[j]/a[3]));
         float t=j?d.texture.height:d.texture.width;
         uv_error=std::max(uv_error,std::abs(sv.texcoord[j]/t-(j?q.v:q.u)));
       }
       z_error=std::max(z_error,std::abs(sv.position[2]*(.48f/65535.f)-a[2]/a[3]));
    }
 }
 baseline::vita_bridge::Renderer a;
 candidate::vita_bridge::Renderer b;
 bool permissive=true,good=true;
 void invalidate_key(){a.invalidate_key();b.invalidate_key();}
 unsigned draws=0,submitted=0;
 explicit Renderer(const psprecomp::GuestMemory&m):a(m),b(m){a.permissive=b.permissive=true;}
 void finish_gpu(){b.finish_gpu();}
 bool begin(unsigned bg){bool x=a.begin(bg),y=b.begin(bg);if(x!=y)abort();return y;}
 bool draw(const mhp2g::gpu::DrawCall& d){
 bool x,y;
 test(d);
 const auto candidateDraw=[&]{
   if(!raw.translate(d))return b.draw(d);
   mhp2g::gpu::DrawCall copy=d;
   copy.vertices.swap(raw.vertices);
   if(raw.gather)copy.indices=raw.source;
   bool ok=b.draw(copy);
   copy.vertices.swap(raw.vertices);
   return ok;
 };
 if(baseline::frame%2){x=a.draw(d);y=candidateDraw();}else{y=candidateDraw();x=a.draw(d);}
 if(x!=y)abort();draws=b.draws;submitted=b.submitted;return y;}
 void end(){a.end();b.end();
 if(!stream.flush([this](const auto&...args){return issue(args...);})||submittedIndices!=seen+cut_out){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
 join();if(serial!=parallel){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
 if(measure())fprintf(stderr,"pages %u %llu %llu 0 %llu\n",baseline::frame,(unsigned long long)oneNs,(unsigned long long)twoNs,(unsigned long long)order);
 oneNs=twoNs=0;
 fprintf(stderr,"digest %u %llu\n",baseline::frame,(unsigned long long)serial);
 if(clip){fprintf(stderr,"fatal line %u\n",__LINE__);std::abort();}
 fprintf(stderr,"boundary %u %u %u %u %u\n",baseline::frame,boundaries,cut_refs,cut_out,empty_count);
 boundaries=cut_refs=cut_out=empty_count=0;
 fprintf(stderr,"shadow %u %u %u %u %u %u %.8g %.8g %.8g\n",baseline::frame,routed,weighted,stream.submits,seen,clip,worst,uv_error,z_error);
 routed=weighted=stream.submits=seen=clip=submittedIndices=0;worst=uv_error=z_error=0;
 fprintf(stderr,"raw %u %u %u %u %u\n",baseline::frame,raw.calls,raw.weighted,raw.indices,raw.mismatch);
 raw.calls=raw.weighted=raw.indices=raw.mismatch=0;if(a.good!=b.good)abort();}
};
}
