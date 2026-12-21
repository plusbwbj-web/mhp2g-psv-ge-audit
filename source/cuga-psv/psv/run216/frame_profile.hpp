#pragma once
#include <psp2/kernel/processmgr.h>
#include <cstdio>
namespace frameprofile {
using Tick=unsigned long long;
inline Tick now(){return sceKernelGetProcessTimeWide();}
struct Counters{ Tick ge,draw,texture,projection,present,pad,audio; };
inline Counters c{};
inline Tick start=0;
inline bool detail=false;
struct Timer{
 Tick &value; Tick begin;
 Timer(Tick& v,bool enabled=true):value(v),begin(enabled?now():0){}
 ~Timer(){if(begin)value+=now()-begin;}
};
// Track exclusive host scopes on existing detailed frames only. Imports
// include rendering. The boundary can occur inside sceDisplaySetFrameBuf.
enum Bucket { Other, Interpreter, Import };
inline Bucket active=Other;
inline Tick split[3]{}, pivot=0, swap=0, wait=0;
inline unsigned fallbacks=0, imports=0;
// Reuse existing detail ticks: distinguish one long gap from many small ones.
inline Tick longest=0, large_sum=0;
inline unsigned large_count=0;
inline unsigned gap_f=0,gap_i=0,gap_next=0;
inline void account(Tick t, unsigned next=0){
 if(detail){
   const Tick gap=t-pivot;
   split[active]+=gap;
   if(active==Other){
     if(gap>longest){longest=gap;gap_f=fallbacks;gap_i=imports;gap_next=next;}
     if(gap>=1000){large_sum+=gap;++large_count;}
   }
 }
 pivot=t;
}
struct Scope {
 Bucket saved;
 explicit Scope(Bucket b):saved(active){
   if(detail){account(now(),unsigned(b));if(b==Interpreter)++fallbacks;else ++imports;}
   active=b;
 }
 ~Scope(){if(detail)account(now());active=saved;}
};
inline void finish(unsigned frame,unsigned calls){
 Tick t=now();
 account(t);
 if(start && detail && calls>8000)
   std::fprintf(stderr,"[split] %u %llu %llu %llu %llu %llu %u %u\n[gap] %u %llu %llu %u\n[gap-loc] %u %u %u %u\n",frame,split[0],split[1],split[2],swap,wait,fallbacks,imports,frame,longest,large_sum,large_count,frame,gap_f,gap_i,gap_next);
 longest=large_sum=0;large_count=0;
 split[0]=split[1]=split[2]=swap=wait=0;fallbacks=imports=0;
 if(start && calls>8000){
   static char lines[4096];
   static unsigned used=0;
   int n=std::snprintf(lines+used,sizeof(lines)-used,
     "[perf] %u %u %d %llu %llu %llu %llu %llu %llu %llu %llu\n",
     frame,calls,int(detail),t-start,c.ge,c.draw,c.texture,c.projection,c.present,c.pad,c.audio);
   if(n>0 && unsigned(n)<sizeof(lines)-used)used+=n;
   if(frame%16==0||used>3700){
      std::fwrite(lines,1,used,stderr);std::fflush(stderr);used=0;
   }
 }
 c={};start=t;detail=(frame%8==7);
}
}
