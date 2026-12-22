"""Generate private R series from unchanged ARM archives and only three rebuilt TUs."""
from pathlib import Path
import shutil,sys
p=Path(__file__).resolve().parent.parent
def read(f):return f.read_text(encoding='utf-8-sig')
def write(f,s):f.write_text(s,encoding='utf8')
for id in (214,215,216):
    src=min(id,215)
    ver=f'2.{id-200}R'
    q=p/f'fp{src}'
    d=p/f'run{id}'
    b=Path(f'work/cuga-psv/psv/ar7/b{id}').resolve()
    b.mkdir(exist_ok=True)
    assert not (b/'eboot.bin').exists()
    d.mkdir(exist_ok=True)
    for f in q.glob('*.hpp'):shutil.copyfile(f,d/f.name)
    for f in Path(f'D:/psv-AR-fp/fp{src}').glob('*.o'):
        if f.name not in ['main.o','boot_probe.o','boot_media.o']:shutil.copyfile(f,b/f.name)
    s=read(q/'main.cpp').replace('2.'+str(src-200),ver)
    s=s.replace('int main() {','''#include <psp2/kernel/sysmem.h>
int main() {
    SceKernelFreeMemorySizeInfo entry{};entry.size=sizeof entry;
    int rcEntry=sceKernelGetFreeMemorySize(&entry);''')
    s=s.replace('    vita2d_init_advanced','    note("entry rc=%d user=%d cdram=%d phycont=%d",rcEntry,entry.size_user,entry.size_cdram,entry.size_phycont);\n    vita2d_init_advanced')
    i=s.index('    SceUID return_fd')
    j=s.index('    if (status_log != nullptr) std::fclose',i)
    s=s[:i]+'    vita2d_wait_rendering_done();\n'+s[j:]
    s=s.replace('vita2d_fini();','vita2d_fini();\n    STEP("gxm-finalized");')
    write(d/'main.cpp',s)
    s=read(q/'boot_probe.cpp').replace('psvhost::replay_frame=0;', 'safe_close_counter=0;guard.start();psvhost::replay_frame=0;')
    s=s.replace('if(psvhost::replay_frame>=1989)', 'if((++safe_close_counter & 255u)==0u){++session_guard::pulse;if(session_guard::check(r))return;}\n                        if(psvhost::replay_frame>=1989)')
    assert s.count('guard.start()')==2
    write(d/'boot_probe.cpp',s)
    s=read(q/'psv_media.cpp')
    if id==216:
        for name in ('gxm.hpp','measured_renderer.hpp','meter.hpp','measured_queue.hpp'):
            shutil.copyfile(p/'perf'/name,d/name)
        s=read(p/'perf/measured.cpp')
    else:
        line='    const std::uint32_t triangles = state.renderer->submitted;'
        assert s.count(line)==1
        s=s.replace(line,'').replace('    const bool good = state.renderer->good;',line+'\n    const bool good = state.renderer->good;')
        t=read(p/'perf/measured.cpp')
        s=s.replace('    frameprofile::finish(',t[t.index('    static lane_meter::us previous'):t.index('    lane_meter::m.end(')].replace('lane_meter::','frameprofile::').replace('frameprofile::us ','frameprofile::Tick ')+'    frameprofile::finish(')
    s=s.replace('if(!automatic)session_guard::frame','session_guard::frame').replace('if(!automatic && (batchCount','if((batchCount')
    s=s.replace('    frameprofile::finish(','''    if(state.rendered_frames%60==0){
        SceKernelFreeMemorySizeInfo m{};m.size=sizeof m;
        int rc=sceKernelGetFreeMemorySize(&m);
        fprintf(stderr,"[memory] f%u-d%u-ok%d user=%d cdram=%d phycont=%d rc=%d\\n",
          unsigned(state.rendered_frames),calls,int(good),m.size_user,m.size_cdram,m.size_phycont,rc);
    }
    frameprofile::finish(''')
    s=s.replace(f'fp{src}_',f'run{id}_')
    assert 'if((batchCount' in s and '[scene]' in s and '[memory]' in s
    write(d/'psv_media.cpp','#include <psp2/kernel/sysmem.h>\n'+s)
    s=read(p/f'fp{src}.ps1').replace(str(q),str(d)).replace('vita-make-fself -s bridge','vita-make-fself -s -c bridge')
    s=s.replace('$ErrorActionPreference="Stop"',f'''$ErrorActionPreference="Stop"
if(!$SkipDeploy -or $Version -ne "{ver}" -or [IO.Path]::GetFullPath($BuildDir) -ne "{b}"){{throw "private only"}}
$env:FP_LINK="1"''')
    write(d/'build.ps1',s)


