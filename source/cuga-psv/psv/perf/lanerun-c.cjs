const fs=require("fs"),cp=require("child_process"),d="work/pcgame/"+process.argv[2]+"/";fs.mkdirSync(d,{recursive:true});
for(const n of ["ms0","62d40c01.pcm","font.ttf","main.elf"])if(!fs.existsSync(d+n))fs.cpSync("work/pcgame/perf162/"+n,d+n,{recursive:true})
let run='cuLanes';
let r=cp.spawnSync(require('path').resolve('work/pcgame-c/cuLanes.exe'),[],{cwd:d,timeout:600000,env:{...process.env,FRAME_TARGET:process.argv[4]||'1989',FULL182:'1',EPOCH182:'1700000000000000',MHP2G_NO_RENDER:'1',LIMIT:'2200000',TESTPAD:process.argv[3]||'615-645-8,1077-1097-2000,1251-1260-2000,1321-1330-2000,1414-1425-2000'},stdio:['ignore',fs.openSync('work/pcgame-c/'+process.argv[2]+'.out','w'),fs.openSync('work/pcgame-c/'+process.argv[2]+'.log','w')]});
console.log(r.status,r.error);process.exitCode=r.status??1



