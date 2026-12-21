#pragma once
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
