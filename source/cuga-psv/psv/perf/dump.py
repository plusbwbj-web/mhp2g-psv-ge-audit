"""Generate a PC-only one-frame capture exporter for the PSV GPU-skinning microbenchmark.
Does not touch the PSV, the emulator, saves, the AOT libraries or the old packages.
Writes dump_media.hpp, dump_media.cpp, dumpbuild.cjs and dumprun.cjs in the perf dir.
The runtime dump happens in the worker-side compare(), before `captured.clear()`.
"""
from pathlib import Path
p=Path(__file__).parent
d=p.parent
def read(f):return f.read_text(encoding='utf-8-sig')
def put(f,s):f.write_text(s,encoding='utf-8')

s=read(d/'stress_media.hpp')
if '(f>=1690&&f<=1900)' in s:
    s=s.replace('(f>=1690&&f<=1900)','(f>=1690&&f<=1900)||(f>=1980&&f<=1980)',1)
else:
    raise SystemExit('measure window not found')
dump=r'''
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
'''
idx=s.find(' void compare(){')
if idx<0:
    raise SystemExit('cannot find compare')
s=s[:idx]+dump+s[idx:]
needle='  captured.clear();'
if needle not in s:
    raise SystemExit('cannot find captured.clear()')
s=s.replace(needle,'  if(baseline::frame==1980)dump_packets(captured);\n  captured.clear();',1)
put(d/'dump_media.hpp',s)
put(d/'dump_media.cpp',read(d/'stress_media.cpp').replace('stress_media.hpp','dump_media.hpp'))
put(p/'dumpbuild.cjs',read(p/'stressbuild.cjs').replace('stress_media','dump_media').replace('cuLoad','cuDump'))
put(p/'dumprun.cjs',read(p/'stressrun.cjs').replace('cuLoad','cuDump'))
if (p/'stressbuild-c.cjs').exists():
    put(p/'dumpbuild-c.cjs',read(p/'stressbuild-c.cjs').replace('stress_media','dump_media').replace('cuLoad','cuDump'))
if (p/'stressrun-c.cjs').exists():
    put(p/'dumprun-c.cjs',read(p/'stressrun-c.cjs').replace('cuLoad','cuDump'))
print('wrote dump_media.hpp dump_media.cpp dumpbuild.cjs dumprun.cjs (+C variants if present)')
