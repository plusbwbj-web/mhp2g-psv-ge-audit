#include <psp2/kernel/sysmem.h>
#include <stdio.h>
#include <stdint.h>
// No GXM, no runtime, no application input. Every pointer targets the same immutable byte.
extern const unsigned char blob[];
extern const unsigned char *const words[];
int main(void){
 SceKernelFreeMemorySizeInfo m={.size=sizeof m};
 int rc=sceKernelGetFreeMemorySize(&m);
 unsigned bad=0;
 for(unsigned i=0;i<3120000;i++) bad+=words[i]!=blob;
 for(unsigned i=0;i<80*1024*1024;i+=4096) bad+=blob[i]!=0;
 FILE *f=fopen("ux0:data/BridgeCheck/ar7-load.log","wx");
 if(!f)return 2;
 fprintf(f,"ar7 rc=%d user=%d cdram=%d phycont=%d bad=%u end\n",rc,m.size_user,m.size_cdram,m.size_phycont,bad);
 return fclose(f)||rc||bad;
}
