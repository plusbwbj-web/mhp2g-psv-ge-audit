"""Standalone instrumentation for a future private ARM test. No linker, FTP, or package actions."""
from pathlib import Path
p=Path(__file__).parent
d=p.parent
def read(f):return f.read_text(encoding='utf-8-sig')
def put(f,s):f.write_text(s,encoding='utf8')
# Keep counters exclusively on the owner. Publish the sampling bit with the
# immutable page. Read elapsed only after the matching done semaphore.
put(p/'meter.hpp',r'''#pragma once
#include <psp2/kernel/processmgr.h>
#include <cstdio>
namespace lane_meter{
using us=unsigned long long;
inline us now(){return sceKernelGetProcessTimeWide();}
struct Meter{
 us worker[2]{},block=0,issue=0,bytes=0;
 unsigned n[2]{},sub=0,sync=0;
 bool sample=true;
 void end(unsigned frame,unsigned calls,unsigned tris,unsigned submits){
  if(sample){
   us t=now(),overhead=now()-t;
   fprintf(stderr,"[lanes] frame=%u calls=%u tris=%u submits=%u pages=%u,%u work_us=%llu,%llu wait_us=%llu issue_us=%llu indexed=%u bytes=%llu inline=%u clock_us=%llu\n",
    frame,calls,tris,submits,n[0],n[1],worker[0],worker[1],block,issue,sub,bytes,sync,overhead);
  }
  *this={};sample=((frame+1)%32==0);
 }
};
inline Meter m;
struct Issue {
 us t=0;
 Issue(size_t bytes){
  if(m.sample){++m.sub;m.bytes+=bytes;t=now();}
 }
 ~Issue(){if(t)m.issue+=now()-t;}
};
}
''')
s=read(p/'lanes.hpp').replace('#include "gxm.hpp"','#include "gxm.hpp"\n#include "meter.hpp"')
s=s.replace(' bool ok=true;', ' bool probe=false;lane_meter::us elapsed=0;\n bool ok=true;',1)
s=s.replace('   try{p.translate();}catch(...){p.ok=false;}','''   auto t=p.probe?lane_meter::now():0;
   try{p.translate();}catch(...){p.ok=false;}
   if(p.probe)p.elapsed=lane_meter::now()-t;''')
s=s.replace(' void publish(){auto& p=pages[posted++%2];if(running)signal(ready);else p.translate();}',r''' unsigned lane=0;
 void publish(){
  auto& p=pages[posted++%2];p.probe=lane_meter::m.sample;
  if(running)signal(ready);
  else{
   auto t=p.probe?lane_meter::now():0;p.translate();
   if(p.probe){p.elapsed=lane_meter::now()-t;++lane_meter::m.sync;}
  }
 }''')
s=s.replace('if(running)wait(done);','''auto t=p.probe?lane_meter::now():0;
  if(running)wait(done);
  if(p.probe){
   if(running)lane_meter::m.block+=lane_meter::now()-t;
   lane_meter::m.worker[lane]+=p.elapsed;++lane_meter::m.n[lane];
  }''').replace(' void publish(){next().publish();++sent;}',' void publish(){next().lane=sent&1;next().publish();++sent;}')
assert 'p.probe=lane_meter' in s
put(p/'measured_queue.hpp',s)
s=read(p/'lane_renderer.hpp').replace('"lanes.hpp"','"measured_queue.hpp"').replace('        set_game_depth(k.test,k.write,k.function);','        lane_meter::Issue timer(sizeof(cugapsv::Attribute)*v.size()+sizeof(unsigned short)*i.size());\n        set_game_depth(k.test,k.write,k.function);')
assert 'lane_meter::Issue' in s
put(p/'measured_renderer.hpp',s)
s=read(p/'lane_arm.cpp').replace('"lane_renderer.hpp"','"measured_renderer.hpp"')
# end() emits the pending tail. Count its triangles too.
line='    const std::uint32_t triangles = state.renderer->submitted;'
assert s.count(line)==1
s=s.replace(line,'').replace('    const bool good = state.renderer->good;',line+'\n    const bool good = state.renderer->good;')
s=s.replace('    frameprofile::finish(unsigned(state.rendered_frames),calls);','    lane_meter::m.end(unsigned(state.rendered_frames),calls,triangles,state.renderer->submissions);\n    frameprofile::finish(unsigned(state.rendered_frames),calls);')
assert 'lane_meter::m.end' in s
put(p/'measured.cpp',s)
# Keep the same frameprofile definition in all TUs. Add an independent clock
# for frames suppressed by the original >8000-call threshold.
s=s.replace('    lane_meter::m.end(',r'''    static lane_meter::us previous=0;
    auto stamp=lane_meter::now();
    if(previous && calls<=8000 && state.rendered_frames%16==0)
      fprintf(stderr,"[scene] frame=%u wall_us=%llu ge_us=%llu present_us=%llu audio_us=%llu detail=%d calls=%u tris=%u submits=%u\n",
        unsigned(state.rendered_frames),stamp-previous,frameprofile::c.ge,frameprofile::c.present,frameprofile::c.audio,
        int(frameprofile::detail),calls,triangles,state.renderer->submissions);
    previous=stamp;
    lane_meter::m.end(''')
s=s.replace('state.rendered_frames%16==0','(state.rendered_frames%16==0 || state.rendered_frames%16==3)')
put(p/'measured.cpp',s)
put(p/'meter.ps1',read(p/'lane_arm.ps1').replace('lane_arm.cpp','measured.cpp').replace('lanes.o','meter.o'))


