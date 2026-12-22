require('fs').mkdirSync('work/pcgame-c',{recursive:true});
const fs=require('fs'),cp=require('child_process'),zig='work/zigpkg/ziglang/zig.exe',p='work/overlap196/',d='work/pcgame/',l='outputs/BridgeLab/',c='work/cuga-full/',h=c+'profiles/mhp2g/host/';
const split=s=>s.split(' ');
const args=split('c++ -std=c++20 -O1 -ffp-contract=off -g0 -DNDEBUG -Iwork/cuga-full/profiles/mhp2g/host/hle -Iwork/bench174/mock -Iwork/bench166 -Iwork/bench164 -I'+l+'include -I'+l+'host -I'+l+'third_party -I'+c+'include -I'+h+' -I'+h+'../third_party -Iwork/port/generated -I'+p);
function write(n,s){if(!fs.existsSync(d+n)||fs.readFileSync(d+n,'utf8')!==s)fs.writeFileSync(d+n,s)}
const files=[...split('path_probe pair_media path_iso path_hle boot_font_support').map(x=>d+x),...split('atrac_pcm nid_table host_stubs').map(x=>p+x),'work/port/generated/generated_registry',...split('demo_task cont_task demo_sub stage139 guard partial generated_unit_0064 generated_unit_0018 generated_unit_0047 generated_unit_0017 generated_unit_0021 generated_unit_0048 generated_unit_0002 generated_unit_0035 generated_unit_0023 generated_unit_0024 generated_unit_0037 generated_unit_0040 generated_unit_0049').map(x=>'work/hot/'+x),...split('kernel/kernel audio/sas_core hle/hle_threadman hle/hle_io hle/hle_savedata hle/hle_system hle/hle_sysmem hle/hle_font fonts/game_font').map(x=>h+x),...split('guest_memory tests/perf_stubs host/audio/guest_pcm host/gpu/ge_state host/gpu/texture_decode host/save_data/aes128 host/save_data/param_sfo host/save_data/savedata_crypto host/save_data/savedata_store host/save_data/save_transfer host/platform/file_tree host/platform/utf8_path runtime/decoder runtime/deflate runtime/elf32 runtime/interpreter runtime/nid_registry runtime/program_analysis runtime/runtime runtime/sha256').map(x=>l+x)].map(x=>x+'.cpp').concat(l+'third_party/tiny_aes/aes.c');
files[files.indexOf('work/pcgame/pair_media.cpp')]='work/cuga-psv/psv/stress_media.cpp';files[files.indexOf('outputs/BridgeLab/host/gpu/ge_state.cpp')]='work/cuga-psv/profiles/mhp2g/host/gpu/ge_state.cpp';files[files.indexOf('outputs/BridgeLab/runtime/runtime.cpp')]='work/bench168/p168rt.cpp';files[files.indexOf('work/cuga-full/profiles/mhp2g/host/kernel/kernel.cpp')]='work/bench166/p166kernel.cpp';files[files.indexOf('outputs/BridgeLab/runtime/interpreter.cpp')]='work/bench170/interp170.cpp';files[files.indexOf(h+'hle/hle_system.cpp')]='work/bench182/rtc182.cpp';const local='work/cuga-psv/psv/';
files[files.indexOf('work/pcgame/path_probe.cpp')]=local+'fixed_host.cpp';
const subset=files.filter(f=>!f.includes('work/hot/')&&!f.endsWith('generated_registry.cpp')&&!f.endsWith('p168rt.cpp'));
subset.push(local+'static_aot.cpp',local+'runtime_psv.cpp',local+'private/imports.cpp');
const remake=f=>f.endsWith('path_probe.cpp')||f.startsWith(local)&&!f.endsWith('boundary.cpp');
const obj=f=>remake(f)?local+'private/pc/'+f.split('/').pop()+'.o':f.includes('cuga-psv/')?local+f.split('/').pop()+'.o':d+f.split('/').pop()+'.o';
async function run(a){return new Promise(resolve=>{const child=cp.spawn(zig,a,{stdio:'inherit'});child.on('exit',resolve)})}
let todo=[local+"stress_media.cpp"],fail=0;
async function build(){while(todo.length){let f=todo.shift();if(fs.existsSync(obj(f))&&fs.statSync(obj(f)).mtime>fs.statSync(f).mtime&&!f.startsWith(local))continue;console.log(f);if(await run([...args.slice(0,1),'-Iwork/cuga-psv/profiles/mhp2g/host','-I'+local+'boundary','-Iwork/pcgame','-Iwork/cuga-psv/include',...(f.endsWith('static_aot.cpp')?['-Iwork/cuga-psv/profiles/mhp2g/host']:[]),...args.slice(1),'-x','c++','-c',f,'-o',obj(f)])!==0)fail++}}
Promise.all([build(),build(),build()]).then(async()=>{if(!fail&&fs.existsSync(local+'private/pc/units.rsp'))fail=await run(['c++',...subset.map(obj),'@'+local+'private/pc/units.rsp','-o','work/pcgame-c/cuLoad.exe']);process.exitCode=fail})





