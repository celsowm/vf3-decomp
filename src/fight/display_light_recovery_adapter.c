/* Static C ABI adapters. Generated with tools/oracle/translate_adapters.py.
 * Matrix operations are hand-written in matrix_family.c; unknown code fails.
 * Executed opcodes are checked against the untouched identity image. */
#include "fight/matrix_family.h"
#include "fight/sh4_fpu.h"
#include <math.h>
#include <string.h>
#define read vf3_matrix_read
#define write vf3_matrix_write
#define pref vf3_matrix_pref
void vf3_matrix_pref(const vf3_ram_map*,uint32_t);
static float as_float(uint32_t u) { float f; memcpy(&f,&u,4); return f; }
static uint32_t as_bits(float f) { uint32_t u; memcpy(&u,&f,4); return u; }
static uint32_t truncate_float(uint32_t u) { double d=as_float(u); if(isnan(d) || d< -2147483648.0) return 0x80000000u; if(d>=2147483648.0) return 0x7fffffffu; return (uint32_t)(int32_t)d; }
static void divide_step(vf3_matrix_state*s,unsigned n,unsigned m) { uint32_t *r=s->v; unsigned oldq=(r[17]>>8)&1u,sign=(r[17]>>9)&1u,q=r[n]>>31; uint32_t divisor=r[m],shifted=(r[n]<<1)|(r[17]&1u); r[n]=oldq==sign?shifted-divisor:shifted+divisor; unsigned carry=oldq==sign?r[n]>shifted:r[n]<shifted; q^=carry^sign; r[17]=(r[17]&~0x101u)|(q<<8)|(q==sign); }
int vf3_display_light_recovery(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
uint32_t *r=s->v,*fr=r+21,*xf=r+37,target=entry,cond=0,tmp=0; uint64_t wide=0;
/* The code base is the mirror the code runs under: 0x0c, 0x8c or 0xac.  A call hands the callee the mirror it jumped to (the router masks the entry PC to 29 bits, which loses it); a direct entry falls back to the alias the caller left in the link register. */
uint32_t code_base=(vf3_matrix_call_alias_pc==(entry&0x1fffffffu))?vf3_matrix_call_alias:(((entry&0xff000000u)==0x8c000000u)?(((r[16]&0xff000000u)==0x0c000000u)?0x0c000000u:0x8c000000u):(entry&0xff000000u));
dispatch:
if(!s->budget--) goto unsupported;
switch(target&0x1fffffffu) {
case 0x0c0487b6u: goto P_0c0487b6;
case 0x0c0487b8u: goto P_0c0487b8;
case 0x0c0487bau: goto P_0c0487ba;
case 0x0c0487bcu: goto P_0c0487bc;
case 0x0c0487beu: goto P_0c0487be;
case 0x0c0487c0u: goto P_0c0487c0;
case 0x0c0487c2u: goto P_0c0487c2;
case 0x0c0487c4u: goto P_0c0487c4;
case 0x0c0487c6u: goto P_0c0487c6;
case 0x0c0487c8u: goto P_0c0487c8;
case 0x0c0487cau: goto P_0c0487ca;
case 0x0c0487ccu: goto P_0c0487cc;
case 0x0c0487ceu: goto P_0c0487ce;
case 0x0c0487d0u: goto P_0c0487d0;
case 0x0c0487d2u: goto P_0c0487d2;
case 0x0c0487d4u: goto P_0c0487d4;
case 0x0c0487d6u: goto P_0c0487d6;
case 0x0c0487d8u: goto P_0c0487d8;
case 0x0c0487dau: goto P_0c0487da;
case 0x0c0487dcu: goto P_0c0487dc;
case 0x0c0487deu: goto P_0c0487de;
case 0x0c0487e0u: goto P_0c0487e0;
case 0x0c0487e2u: goto P_0c0487e2;
case 0x0c0487e4u: goto P_0c0487e4;
case 0x0c0487e6u: goto P_0c0487e6;
case 0x0c0487e8u: goto P_0c0487e8;
case 0x0c0487eau: goto P_0c0487ea;
case 0x0c0487ecu: goto P_0c0487ec;
case 0x0c0487eeu: goto P_0c0487ee;
case 0x0c0487f0u: goto P_0c0487f0;
case 0x0c0487f2u: goto P_0c0487f2;
case 0x0c0487f4u: goto P_0c0487f4;
case 0x0c0487f6u: goto P_0c0487f6;
case 0x0c0487f8u: goto P_0c0487f8;
case 0x0c0487fau: goto P_0c0487fa;
case 0x0c0487fcu: goto P_0c0487fc;
case 0x0c0487feu: goto P_0c0487fe;
case 0x0c048800u: goto P_0c048800;
case 0x0c048802u: goto P_0c048802;
case 0x0c048804u: goto P_0c048804;
case 0x0c048806u: goto P_0c048806;
case 0x0c048808u: goto P_0c048808;
case 0x0c04880au: goto P_0c04880a;
case 0x0c04880cu: goto P_0c04880c;
case 0x0c04880eu: goto P_0c04880e;
case 0x0c048810u: goto P_0c048810;
case 0x0c048812u: goto P_0c048812;
case 0x0c048814u: goto P_0c048814;
case 0x0c048816u: goto P_0c048816;
case 0x0c048818u: goto P_0c048818;
case 0x0c04881au: goto P_0c04881a;
case 0x0c04881cu: goto P_0c04881c;
case 0x0c04881eu: goto P_0c04881e;
case 0x0c048820u: goto P_0c048820;
case 0x0c048822u: goto P_0c048822;
case 0x0c048824u: goto P_0c048824;
case 0x0c048826u: goto P_0c048826;
case 0x0c048828u: goto P_0c048828;
case 0x0c04882au: goto P_0c04882a;
case 0x0c04882cu: goto P_0c04882c;
case 0x0c04882eu: goto P_0c04882e;
case 0x0c048830u: goto P_0c048830;
case 0x0c048832u: goto P_0c048832;
case 0x0c048834u: goto P_0c048834;
case 0x0c048836u: goto P_0c048836;
case 0x0c048838u: goto P_0c048838;
case 0x0c04883au: goto P_0c04883a;
case 0x0c04883cu: goto P_0c04883c;
case 0x0c04883eu: goto P_0c04883e;
case 0x0c048840u: goto P_0c048840;
case 0x0c048842u: goto P_0c048842;
case 0x0c048844u: goto P_0c048844;
case 0x0c048846u: goto P_0c048846;
case 0x0c048848u: goto P_0c048848;
case 0x0c04884au: goto P_0c04884a;
case 0x0c04884cu: goto P_0c04884c;
case 0x0c04884eu: goto P_0c04884e;
case 0x0c048850u: goto P_0c048850;
case 0x0c048852u: goto P_0c048852;
case 0x0c048854u: goto P_0c048854;
case 0x0c048856u: goto P_0c048856;
case 0x0c048858u: goto P_0c048858;
case 0x0c04885au: goto P_0c04885a;
case 0x0c04885cu: goto P_0c04885c;
case 0x0c04885eu: goto P_0c04885e;
case 0x0c048860u: goto P_0c048860;
case 0x0c048862u: goto P_0c048862;
case 0x0c048864u: goto P_0c048864;
case 0x0c048866u: goto P_0c048866;
case 0x0c048868u: goto P_0c048868;
case 0x0c04886au: goto P_0c04886a;
case 0x0c04886cu: goto P_0c04886c;
case 0x0c04886eu: goto P_0c04886e;
case 0x0c048870u: goto P_0c048870;
case 0x0c048872u: goto P_0c048872;
case 0x0c048874u: goto P_0c048874;
case 0x0c048876u: goto P_0c048876;
case 0x0c048878u: goto P_0c048878;
case 0x0c04887au: goto P_0c04887a;
case 0x0c04887cu: goto P_0c04887c;
case 0x0c048880u: goto P_0c048880;
case 0x0c048882u: goto P_0c048882;
case 0x0c048884u: goto P_0c048884;
case 0x0c048886u: goto P_0c048886;
case 0x0c048888u: goto P_0c048888;
case 0x0c04888au: goto P_0c04888a;
case 0x0c04888cu: goto P_0c04888c;
case 0x0c04888eu: goto P_0c04888e;
case 0x0c048890u: goto P_0c048890;
case 0x0c048892u: goto P_0c048892;
case 0x0c048894u: goto P_0c048894;
case 0x0c048896u: goto P_0c048896;
case 0x0c048898u: goto P_0c048898;
case 0x0c04889au: goto P_0c04889a;
case 0x0c04889cu: goto P_0c04889c;
case 0x0c04889eu: goto P_0c04889e;
case 0x0c0488a0u: goto P_0c0488a0;
case 0x0c0488a2u: goto P_0c0488a2;
case 0x0c0488a4u: goto P_0c0488a4;
case 0x0c0488a6u: goto P_0c0488a6;
case 0x0c0488a8u: goto P_0c0488a8;
case 0x0c0488aau: goto P_0c0488aa;
case 0x0c0488acu: goto P_0c0488ac;
case 0x0c0488aeu: goto P_0c0488ae;
case 0x0c0488b0u: goto P_0c0488b0;
case 0x0c0488b2u: goto P_0c0488b2;
case 0x0c0488b4u: goto P_0c0488b4;
case 0x0c0488b6u: goto P_0c0488b6;
case 0x0c0488b8u: goto P_0c0488b8;
case 0x0c0488bau: goto P_0c0488ba;
case 0x0c0488bcu: goto P_0c0488bc;
case 0x0c0488beu: goto P_0c0488be;
case 0x0c0488c0u: goto P_0c0488c0;
default: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!s->lost_pc) s->lost_pc=target; if(!vf3_matrix_family(target,s,ram)) return 0; return 1;
}
P_0c0487b6: /* original f4e9, guest PC 0x0c0487b6 */
if(!s->budget--) { s->failed_pc=0x0c0487b6u; return 0; }
vf3_matrix_load(s,ram,4,r[14]);
r[14]+=(r[18]&0x100000u)?8:4;
goto P_0c0487b8;
P_0c0487b8: /* original f6e9, guest PC 0x0c0487b8 */
if(!s->budget--) { s->failed_pc=0x0c0487b8u; return 0; }
vf3_matrix_load(s,ram,6,r[14]);
r[14]+=(r[18]&0x100000u)?8:4;
goto P_0c0487ba;
P_0c0487ba: /* original f28d, guest PC 0x0c0487ba */
if(!s->budget--) { s->failed_pc=0x0c0487bau; return 0; }
fr[2]=0;
goto P_0c0487bc;
P_0c0487bc: /* original f270, guest PC 0x0c0487bc */
if(!s->budget--) { s->failed_pc=0x0c0487bcu; return 0; }
fr[2]=vf3_fpu_binary(fr[2],fr[7],r[18],'+');
goto P_0c0487be;
P_0c0487be: /* original f79d, guest PC 0x0c0487be */
if(!s->budget--) { s->failed_pc=0x0c0487beu; return 0; }
fr[7]=0x3f800000u;
goto P_0c0487c0;
P_0c0487c0: /* original 7640, guest PC 0x0c0487c0 */
if(!s->budget--) { s->failed_pc=0x0c0487c0u; return 0; }
r[6]+=0x00000040u;
goto P_0c0487c2;
P_0c0487c2: /* original f38d, guest PC 0x0c0487c2 */
if(!s->budget--) { s->failed_pc=0x0c0487c2u; return 0; }
fr[3]=0;
goto P_0c0487c4;
P_0c0487c4: /* original 7520, guest PC 0x0c0487c4 */
if(!s->budget--) { s->failed_pc=0x0c0487c4u; return 0; }
r[5]+=0x00000020u;
goto P_0c0487c6;
P_0c0487c6: /* original f0e9, guest PC 0x0c0487c6 */
if(!s->budget--) { s->failed_pc=0x0c0487c6u; return 0; }
vf3_matrix_load(s,ram,0,r[14]);
r[14]+=(r[18]&0x100000u)?8:4;
goto P_0c0487c8;
P_0c0487c8: /* original f5fd, guest PC 0x0c0487c8 */
if(!s->budget--) { s->failed_pc=0x0c0487c8u; return 0; }
if(!vf3_fpu_ftrv(xf,fr+4,r[18],fr+4)) goto unsupported;
goto P_0c0487ca;
P_0c0487ca: /* original fb8d, guest PC 0x0c0487ca */
if(!s->budget--) { s->failed_pc=0x0c0487cau; return 0; }
fr[11]=0;
goto P_0c0487cc;
P_0c0487cc: /* original 61e6, guest PC 0x0c0487cc */
if(!s->budget--) { s->failed_pc=0x0c0487ccu; return 0; }
tmp=read(ram,r[14],4);
r[14]+=4;
r[1]=tmp;
goto P_0c0487ce;
P_0c0487ce: /* original 4310, guest PC 0x0c0487ce */
if(!s->budget--) { s->failed_pc=0x0c0487ceu; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c0487d0;
P_0c0487d0: /* original 62e6, guest PC 0x0c0487d0 */
if(!s->budget--) { s->failed_pc=0x0c0487d0u; return 0; }
tmp=read(ram,r[14],4);
r[14]+=4;
r[2]=tmp;
goto P_0c0487d2;
P_0c0487d2: /* original 8d11, guest PC 0x0c0487d2 */
if(!s->budget--) { s->failed_pc=0x0c0487d2u; return 0; }
cond=r[17]&1u;
tmp=read(ram,r[4],4);
r[0]=tmp;
if(cond) { goto P_0c0487f8; }
goto P_0c0487d6;
P_0c0487d4: /* original 6042, guest PC 0x0c0487d4 */
if(!s->budget--) { s->failed_pc=0x0c0487d4u; return 0; }
tmp=read(ram,r[4],4);
r[0]=tmp;
goto P_0c0487d6;
P_0c0487d6: /* original f3ed, guest PC 0x0c0487d6 */
if(!s->budget--) { s->failed_pc=0x0c0487d6u; return 0; }
if(!vf3_fpu_fipr(fr+12,fr+0,r[18],fr+3)) goto unsupported;
goto P_0c0487d8;
P_0c0487d8: /* original 5e41, guest PC 0x0c0487d8 */
if(!s->budget--) { s->failed_pc=0x0c0487d8u; return 0; }
r[14]=read(ram,r[4]+4,4);
goto P_0c0487da;
P_0c0487da: /* original c801, guest PC 0x0c0487da */
if(!s->budget--) { s->failed_pc=0x0c0487dau; return 0; }
r[17]=(r[17]&~1u)|(((r[0]&1u)==0)!=0);
goto P_0c0487dc;
P_0c0487dc: /* original f79d, guest PC 0x0c0487dc */
if(!s->budget--) { s->failed_pc=0x0c0487dcu; return 0; }
fr[7]=0x3f800000u;
goto P_0c0487de;
P_0c0487de: /* original 8f0e, guest PC 0x0c0487de */
if(!s->budget--) { s->failed_pc=0x0c0487deu; return 0; }
cond=r[17]&1u;
fr[7]=vf3_fpu_binary(fr[7],fr[4],r[18],'/');
if(!cond) { goto P_0c0487fe; }
goto P_0c0487e2;
P_0c0487e0: /* original f743, guest PC 0x0c0487e0 */
if(!s->budget--) { s->failed_pc=0x0c0487e0u; return 0; }
fr[7]=vf3_fpu_binary(fr[7],fr[4],r[18],'/');
goto P_0c0487e2;
P_0c0487e2: /* original 7408, guest PC 0x0c0487e2 */
if(!s->budget--) { s->failed_pc=0x0c0487e2u; return 0; }
r[4]+=0x00000008u;
goto P_0c0487e4;
P_0c0487e4: /* original 0483, guest PC 0x0c0487e4 */
if(!s->budget--) { s->failed_pc=0x0c0487e4u; return 0; }
if((r[4]&0xFC000000u)==0xE0000000u) pref(ram,r[4]);
goto P_0c0487e6;
P_0c0487e6: /* original f3b5, guest PC 0x0c0487e6 */
if(!s->budget--) { s->failed_pc=0x0c0487e6u; return 0; }
r[17]=(r[17]&~1u)|((as_float(fr[3])>as_float(fr[11]))!=0);
goto P_0c0487e8;
P_0c0487e8: /* original 3e4c, guest PC 0x0c0487e8 */
if(!s->budget--) { s->failed_pc=0x0c0487e8u; return 0; }
r[14]+=r[4];
goto P_0c0487ea;
P_0c0487ea: /* original ff1d, guest PC 0x0c0487ea */
if(!s->budget--) { s->failed_pc=0x0c0487eau; return 0; }
r[53]=fr[15];
goto P_0c0487ec;
P_0c0487ec: /* original f8ed, guest PC 0x0c0487ec */
if(!s->budget--) { s->failed_pc=0x0c0487ecu; return 0; }
if(!vf3_fpu_fipr(fr+0,fr+8,r[18],fr+11)) goto unsupported;
goto P_0c0487ee;
P_0c0487ee: /* original 0e83, guest PC 0x0c0487ee */
if(!s->budget--) { s->failed_pc=0x0c0487eeu; return 0; }
if((r[14]&0xFC000000u)==0xE0000000u) pref(ram,r[14]);
goto P_0c0487f0;
P_0c0487f0: /* original 8f0e, guest PC 0x0c0487f0 */
if(!s->budget--) { s->failed_pc=0x0c0487f0u; return 0; }
cond=r[17]&1u;
fr[2]=r[53];
if(!cond) { goto P_0c048810; }
goto P_0c0487f4;
P_0c0487f2: /* original f20d, guest PC 0x0c0487f2 */
if(!s->budget--) { s->failed_pc=0x0c0487f2u; return 0; }
fr[2]=r[53];
goto P_0c0487f4;
P_0c0487f4: /* original a00c, guest PC 0x0c0487f4 */
if(!s->budget--) { s->failed_pc=0x0c0487f4u; return 0; }
fr[2]=vf3_fpu_binary(fr[2],fr[3],r[18],'+');
goto P_0c048810;
P_0c0487f6: /* original f230, guest PC 0x0c0487f6 */
if(!s->budget--) { s->failed_pc=0x0c0487f6u; return 0; }
fr[2]=vf3_fpu_binary(fr[2],fr[3],r[18],'+');
goto P_0c0487f8;
P_0c0487f8: /* original f3ed, guest PC 0x0c0487f8 */
if(!s->budget--) { s->failed_pc=0x0c0487f8u; return 0; }
if(!vf3_fpu_fipr(fr+12,fr+0,r[18],fr+3)) goto unsupported;
goto P_0c0487fa;
P_0c0487fa: /* original f79d, guest PC 0x0c0487fa */
if(!s->budget--) { s->failed_pc=0x0c0487fau; return 0; }
fr[7]=0x3f800000u;
goto P_0c0487fc;
P_0c0487fc: /* original f743, guest PC 0x0c0487fc */
if(!s->budget--) { s->failed_pc=0x0c0487fcu; return 0; }
fr[7]=vf3_fpu_binary(fr[7],fr[4],r[18],'/');
goto P_0c0487fe;
P_0c0487fe: /* original 6e43, guest PC 0x0c0487fe */
if(!s->budget--) { s->failed_pc=0x0c0487feu; return 0; }
r[14]=r[4];
goto P_0c048800;
P_0c048800: /* original 7420, guest PC 0x0c048800 */
if(!s->budget--) { s->failed_pc=0x0c048800u; return 0; }
r[4]+=0x00000020u;
goto P_0c048802;
P_0c048802: /* original f3b5, guest PC 0x0c048802 */
if(!s->budget--) { s->failed_pc=0x0c048802u; return 0; }
r[17]=(r[17]&~1u)|((as_float(fr[3])>as_float(fr[11]))!=0);
goto P_0c048804;
P_0c048804: /* original 0483, guest PC 0x0c048804 */
if(!s->budget--) { s->failed_pc=0x0c048804u; return 0; }
if((r[4]&0xFC000000u)==0xE0000000u) pref(ram,r[4]);
goto P_0c048806;
P_0c048806: /* original f8ed, guest PC 0x0c048806 */
if(!s->budget--) { s->failed_pc=0x0c048806u; return 0; }
if(!vf3_fpu_fipr(fr+0,fr+8,r[18],fr+11)) goto unsupported;
goto P_0c048808;
P_0c048808: /* original ff1d, guest PC 0x0c048808 */
if(!s->budget--) { s->failed_pc=0x0c048808u; return 0; }
r[53]=fr[15];
goto P_0c04880a;
P_0c04880a: /* original 8f01, guest PC 0x0c04880a */
if(!s->budget--) { s->failed_pc=0x0c04880au; return 0; }
cond=r[17]&1u;
fr[2]=r[53];
if(!cond) { goto P_0c048810; }
goto P_0c04880e;
P_0c04880c: /* original f20d, guest PC 0x0c04880c */
if(!s->budget--) { s->failed_pc=0x0c04880cu; return 0; }
fr[2]=r[53];
goto P_0c04880e;
P_0c04880e: /* original f230, guest PC 0x0c04880e */
if(!s->budget--) { s->failed_pc=0x0c04880eu; return 0; }
fr[2]=vf3_fpu_binary(fr[2],fr[3],r[18],'+');
goto P_0c048810;
P_0c048810: /* original 2888, guest PC 0x0c048810 */
if(!s->budget--) { s->failed_pc=0x0c048810u; return 0; }
r[17]=(r[17]&~1u)|(((r[8]&r[8])==0)!=0);
goto P_0c048812;
P_0c048812: /* original f38d, guest PC 0x0c048812 */
if(!s->budget--) { s->failed_pc=0x0c048812u; return 0; }
fr[3]=0;
goto P_0c048814;
P_0c048814: /* original 8d0c, guest PC 0x0c048814 */
if(!s->budget--) { s->failed_pc=0x0c048814u; return 0; }
cond=r[17]&1u;
r[17]=(r[17]&~1u)|((as_float(fr[11])>as_float(fr[3]))!=0);
if(cond) { goto P_0c048830; }
goto P_0c048818;
P_0c048816: /* original fb35, guest PC 0x0c048816 */
if(!s->budget--) { s->failed_pc=0x0c048816u; return 0; }
r[17]=(r[17]&~1u)|((as_float(fr[11])>as_float(fr[3]))!=0);
goto P_0c048818;
P_0c048818: /* original f09d, guest PC 0x0c048818 */
if(!s->budget--) { s->failed_pc=0x0c048818u; return 0; }
fr[0]=0x3f800000u;
goto P_0c04881a;
P_0c04881a: /* original fbb2, guest PC 0x0c04881a */
if(!s->budget--) { s->failed_pc=0x0c04881au; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c04881c;
P_0c04881c: /* original 8b08, guest PC 0x0c04881c */
if(!s->budget--) { s->failed_pc=0x0c04881cu; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c048830; }
goto P_0c04881e;
P_0c04881e: /* original fbb0, guest PC 0x0c04881e */
if(!s->budget--) { s->failed_pc=0x0c04881eu; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'+');
goto P_0c048820;
P_0c048820: /* original 6083, guest PC 0x0c048820 */
if(!s->budget--) { s->failed_pc=0x0c048820u; return 0; }
r[0]=r[8];
goto P_0c048822;
P_0c048822: /* original fb05, guest PC 0x0c048822 */
if(!s->budget--) { s->failed_pc=0x0c048822u; return 0; }
r[17]=(r[17]&~1u)|((as_float(fr[11])>as_float(fr[0]))!=0);
goto P_0c048824;
P_0c048824: /* original 7050, guest PC 0x0c048824 */
if(!s->budget--) { s->failed_pc=0x0c048824u; return 0; }
r[0]+=0x00000050u;
goto P_0c048826;
P_0c048826: /* original fb01, guest PC 0x0c048826 */
if(!s->budget--) { s->failed_pc=0x0c048826u; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[0],r[18],'-');
goto P_0c048828;
P_0c048828: /* original 8b02, guest PC 0x0c048828 */
if(!s->budget--) { s->failed_pc=0x0c048828u; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c048830; }
goto P_0c04882a;
P_0c04882a: /* original fbb2, guest PC 0x0c04882a */
if(!s->budget--) { s->failed_pc=0x0c04882au; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c04882c;
P_0c04882c: /* original 0023, guest PC 0x0c04882c */
if(!s->budget--) { s->failed_pc=0x0c04882cu; return 0; }
target=r[0]+0x0c048830u;
fr[3]=vf3_fpu_binary(fr[3],fr[11],r[18],'+');
code_base=target&0xff000000u;
switch(target&0x1fffffffu) {
case 0x0c03b450u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03b4b0u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03b530u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03b620u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03b820u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03bd80u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03c0e0u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03c4a0u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03c4f0u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03c610u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03c6c0u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03c880u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03c940u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03c970u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03cbd0u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03cc60u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03cc90u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
case 0x0c03ccb0u: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); return vf3_matrix_family(target,s,ram);
default: goto dispatch; }
P_0c04882e: /* original f3b0, guest PC 0x0c04882e */
if(!s->budget--) { s->failed_pc=0x0c04882eu; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[11],r[18],'+');
goto P_0c048830;
P_0c048830: /* original f62b, guest PC 0x0c048830 */
if(!s->budget--) { s->failed_pc=0x0c048830u; return 0; }
r[6]-=(r[18]&0x100000u)?8:4;
vf3_matrix_store(s,ram,2,r[6]);
goto P_0c048832;
P_0c048832: /* original f672, guest PC 0x0c048832 */
if(!s->budget--) { s->failed_pc=0x0c048832u; return 0; }
fr[6]=vf3_fpu_binary(fr[6],fr[7],r[18],'*');
goto P_0c048834;
P_0c048834: /* original 2626, guest PC 0x0c048834 */
if(!s->budget--) { s->failed_pc=0x0c048834u; return 0; }
tmp=r[2]; r[6]-=4; write(ram,r[6],tmp,4);
goto P_0c048836;
P_0c048836: /* original f572, guest PC 0x0c048836 */
if(!s->budget--) { s->failed_pc=0x0c048836u; return 0; }
fr[5]=vf3_fpu_binary(fr[5],fr[7],r[18],'*');
goto P_0c048838;
P_0c048838: /* original 2616, guest PC 0x0c048838 */
if(!s->budget--) { s->failed_pc=0x0c048838u; return 0; }
tmp=r[1]; r[6]-=4; write(ram,r[6],tmp,4);
goto P_0c04883a;
P_0c04883a: /* original 2338, guest PC 0x0c04883a */
if(!s->budget--) { s->failed_pc=0x0c04883au; return 0; }
r[17]=(r[17]&~1u)|(((r[3]&r[3])==0)!=0);
goto P_0c04883c;
P_0c04883c: /* original f66b, guest PC 0x0c04883c */
if(!s->budget--) { s->failed_pc=0x0c04883cu; return 0; }
r[6]-=(r[18]&0x100000u)?8:4;
vf3_matrix_store(s,ram,6,r[6]);
goto P_0c04883e;
P_0c04883e: /* original 8d05, guest PC 0x0c04883e */
if(!s->budget--) { s->failed_pc=0x0c04883eu; return 0; }
cond=r[17]&1u;
r[6]-=(r[18]&0x100000u)?8:4;
vf3_matrix_store(s,ram,4,r[6]);
if(cond) { goto P_0c04884c; }
goto P_0c048842;
P_0c048840: /* original f64b, guest PC 0x0c048840 */
if(!s->budget--) { s->failed_pc=0x0c048840u; return 0; }
r[6]-=(r[18]&0x100000u)?8:4;
vf3_matrix_store(s,ram,4,r[6]);
goto P_0c048842;
P_0c048842: /* original 2662, guest PC 0x0c048842 */
if(!s->budget--) { s->failed_pc=0x0c048842u; return 0; }
write(ram,r[6],r[6],4);
goto P_0c048844;
P_0c048844: /* original 0683, guest PC 0x0c048844 */
if(!s->budget--) { s->failed_pc=0x0c048844u; return 0; }
if((r[6]&0xFC000000u)==0xE0000000u) pref(ram,r[6]);
goto P_0c048846;
P_0c048846: /* original 8fb7, guest PC 0x0c048846 */
if(!s->budget--) { s->failed_pc=0x0c048846u; return 0; }
cond=r[17]&1u;
vf3_matrix_load(s,ram,4,r[14]);
r[14]+=(r[18]&0x100000u)?8:4;
if(!cond) { goto P_0c0487b8; }
goto P_0c04884a;
P_0c048848: /* original f4e9, guest PC 0x0c048848 */
if(!s->budget--) { s->failed_pc=0x0c048848u; return 0; }
vf3_matrix_load(s,ram,4,r[14]);
r[14]+=(r[18]&0x100000u)?8:4;
goto P_0c04884a;
P_0c04884a: /* original 0009, guest PC 0x0c04884a */
if(!s->budget--) { s->failed_pc=0x0c04884au; return 0; }
goto P_0c04884c;
P_0c04884c: /* original 60e6, guest PC 0x0c04884c */
if(!s->budget--) { s->failed_pc=0x0c04884cu; return 0; }
tmp=read(ram,r[14],4);
r[14]+=4;
r[0]=tmp;
goto P_0c04884e;
P_0c04884e: /* original e1ff, guest PC 0x0c04884e */
if(!s->budget--) { s->failed_pc=0x0c04884eu; return 0; }
r[1]=0xffffffffu;
goto P_0c048850;
P_0c048850: /* original 4015, guest PC 0x0c048850 */
if(!s->budget--) { s->failed_pc=0x0c048850u; return 0; }
r[17]=(r[17]&~1u)|(((int32_t)r[0]>0)!=0);
goto P_0c048852;
P_0c048852: /* original 2612, guest PC 0x0c048852 */
if(!s->budget--) { s->failed_pc=0x0c048852u; return 0; }
write(ram,r[6],r[1],4);
goto P_0c048854;
P_0c048854: /* original 8f0f, guest PC 0x0c048854 */
if(!s->budget--) { s->failed_pc=0x0c048854u; return 0; }
cond=r[17]&1u;
if((r[6]&0xFC000000u)==0xE0000000u) pref(ram,r[6]);
if(!cond) { goto P_0c048876; }
goto P_0c048858;
P_0c048856: /* original 0683, guest PC 0x0c048856 */
if(!s->budget--) { s->failed_pc=0x0c048856u; return 0; }
if((r[6]&0xFC000000u)==0xE0000000u) pref(ram,r[6]);
goto P_0c048858;
P_0c048858: /* original c880, guest PC 0x0c048858 */
if(!s->budget--) { s->failed_pc=0x0c048858u; return 0; }
r[17]=(r[17]&~1u)|(((r[0]&128u)==0)!=0);
goto P_0c04885a;
P_0c04885a: /* original 63e6, guest PC 0x0c04885a */
if(!s->budget--) { s->failed_pc=0x0c04885au; return 0; }
tmp=read(ram,r[14],4);
r[14]+=4;
r[3]=tmp;
goto P_0c04885c;
P_0c04885c: /* original 890b, guest PC 0x0c04885c */
if(!s->budget--) { s->failed_pc=0x0c04885cu; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c048876; }
goto P_0c04885e;
P_0c04885e: /* original 60e2, guest PC 0x0c04885e */
if(!s->budget--) { s->failed_pc=0x0c04885eu; return 0; }
tmp=read(ram,r[14],4);
r[0]=tmp;
goto P_0c048860;
P_0c048860: /* original 7408, guest PC 0x0c048860 */
if(!s->budget--) { s->failed_pc=0x0c048860u; return 0; }
r[4]+=0x00000008u;
goto P_0c048862;
P_0c048862: /* original f4e9, guest PC 0x0c048862 */
if(!s->budget--) { s->failed_pc=0x0c048862u; return 0; }
vf3_matrix_load(s,ram,4,r[14]);
r[14]+=(r[18]&0x100000u)?8:4;
goto P_0c048864;
P_0c048864: /* original c801, guest PC 0x0c048864 */
if(!s->budget--) { s->failed_pc=0x0c048864u; return 0; }
r[17]=(r[17]&~1u)|(((r[0]&1u)==0)!=0);
goto P_0c048866;
P_0c048866: /* original f6e9, guest PC 0x0c048866 */
if(!s->budget--) { s->failed_pc=0x0c048866u; return 0; }
vf3_matrix_load(s,ram,6,r[14]);
r[14]+=(r[18]&0x100000u)?8:4;
goto P_0c048868;
P_0c048868: /* original 8fa8, guest PC 0x0c048868 */
if(!s->budget--) { s->failed_pc=0x0c048868u; return 0; }
cond=r[17]&1u;
fr[2]=vf3_fpu_binary(fr[2],fr[2],r[18],'-');
if(!cond) { goto P_0c0487bc; }
goto P_0c04886c;
P_0c04886a: /* original f221, guest PC 0x0c04886a */
if(!s->budget--) { s->failed_pc=0x0c04886au; return 0; }
fr[2]=vf3_fpu_binary(fr[2],fr[2],r[18],'-');
goto P_0c04886c;
P_0c04886c: /* original f51d, guest PC 0x0c04886c */
if(!s->budget--) { s->failed_pc=0x0c04886cu; return 0; }
r[53]=fr[5];
goto P_0c04886e;
P_0c04886e: /* original 74e8, guest PC 0x0c04886e */
if(!s->budget--) { s->failed_pc=0x0c04886eu; return 0; }
r[4]+=0xffffffe8u;
goto P_0c048870;
P_0c048870: /* original 0e5a, guest PC 0x0c048870 */
if(!s->budget--) { s->failed_pc=0x0c048870u; return 0; }
r[14]=r[53];
goto P_0c048872;
P_0c048872: /* original afa0, guest PC 0x0c048872 */
if(!s->budget--) { s->failed_pc=0x0c048872u; return 0; }
r[14]+=r[4];
goto P_0c0487b6;
P_0c048874: /* original 3e4c, guest PC 0x0c048874 */
if(!s->budget--) { s->failed_pc=0x0c048874u; return 0; }
r[14]+=r[4];
goto P_0c048876;
P_0c048876: /* original 74e0, guest PC 0x0c048876 */
if(!s->budget--) { s->failed_pc=0x0c048876u; return 0; }
r[4]+=0xffffffe0u;
goto P_0c048878;
P_0c048878: /* original 7620, guest PC 0x0c048878 */
if(!s->budget--) { s->failed_pc=0x0c048878u; return 0; }
r[6]+=0x00000020u;
goto P_0c04887a;
P_0c04887a: /* original 000b, guest PC 0x0c04887a */
if(!s->budget--) { s->failed_pc=0x0c04887au; return 0; }
target=r[16];
r[18]^=0x100000u;
s->pc=target; return ram->oob==0;
P_0c04887c: /* original f3fd, guest PC 0x0c04887c */
if(!s->budget--) { s->failed_pc=0x0c04887cu; return 0; }
r[18]^=0x100000u;
if(!vf3_matrix_family(0x0c04887eu,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c04887eu; return 0; } return 1;
P_0c048880: /* original afd6, guest PC 0x0c048880 */
if(!s->budget--) { s->failed_pc=0x0c048880u; return 0; }
goto P_0c048830;
P_0c048882: /* original 0009, guest PC 0x0c048882 */
if(!s->budget--) { s->failed_pc=0x0c048882u; return 0; }
goto P_0c048884;
P_0c048884: /* original afd4, guest PC 0x0c048884 */
if(!s->budget--) { s->failed_pc=0x0c048884u; return 0; }
goto P_0c048830;
P_0c048886: /* original 0009, guest PC 0x0c048886 */
if(!s->budget--) { s->failed_pc=0x0c048886u; return 0; }
goto P_0c048888;
P_0c048888: /* original afd2, guest PC 0x0c048888 */
if(!s->budget--) { s->failed_pc=0x0c048888u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c048830;
P_0c04888a: /* original f332, guest PC 0x0c04888a */
if(!s->budget--) { s->failed_pc=0x0c04888au; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c04888c;
P_0c04888c: /* original a012, guest PC 0x0c04888c */
if(!s->budget--) { s->failed_pc=0x0c04888cu; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c0488b4;
P_0c04888e: /* original fbb2, guest PC 0x0c04888e */
if(!s->budget--) { s->failed_pc=0x0c04888eu; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c048890;
P_0c048890: /* original a015, guest PC 0x0c048890 */
if(!s->budget--) { s->failed_pc=0x0c048890u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c0488be;
P_0c048892: /* original f332, guest PC 0x0c048892 */
if(!s->budget--) { s->failed_pc=0x0c048892u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c048894;
P_0c048894: /* original a00b, guest PC 0x0c048894 */
if(!s->budget--) { s->failed_pc=0x0c048894u; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c0488ae;
P_0c048896: /* original fbb2, guest PC 0x0c048896 */
if(!s->budget--) { s->failed_pc=0x0c048896u; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c048898;
P_0c048898: /* original a00b, guest PC 0x0c048898 */
if(!s->budget--) { s->failed_pc=0x0c048898u; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c0488b2;
P_0c04889a: /* original fbb2, guest PC 0x0c04889a */
if(!s->budget--) { s->failed_pc=0x0c04889au; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c04889c;
P_0c04889c: /* original a006, guest PC 0x0c04889c */
if(!s->budget--) { s->failed_pc=0x0c04889cu; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c0488ac;
P_0c04889e: /* original fbb2, guest PC 0x0c04889e */
if(!s->budget--) { s->failed_pc=0x0c04889eu; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c0488a0;
P_0c0488a0: /* original a00c, guest PC 0x0c0488a0 */
if(!s->budget--) { s->failed_pc=0x0c0488a0u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c0488bc;
P_0c0488a2: /* original f332, guest PC 0x0c0488a2 */
if(!s->budget--) { s->failed_pc=0x0c0488a2u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c0488a4;
P_0c0488a4: /* original a009, guest PC 0x0c0488a4 */
if(!s->budget--) { s->failed_pc=0x0c0488a4u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c0488ba;
P_0c0488a6: /* original f332, guest PC 0x0c0488a6 */
if(!s->budget--) { s->failed_pc=0x0c0488a6u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c0488a8;
P_0c0488a8: /* original a006, guest PC 0x0c0488a8 */
if(!s->budget--) { s->failed_pc=0x0c0488a8u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c0488b8;
P_0c0488aa: /* original f332, guest PC 0x0c0488aa */
if(!s->budget--) { s->failed_pc=0x0c0488aau; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c0488ac;
P_0c0488ac: /* original f3b2, guest PC 0x0c0488ac */
if(!s->budget--) { s->failed_pc=0x0c0488acu; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[11],r[18],'*');
goto P_0c0488ae;
P_0c0488ae: /* original fbb2, guest PC 0x0c0488ae */
if(!s->budget--) { s->failed_pc=0x0c0488aeu; return 0; }
fr[11]=vf3_fpu_binary(fr[11],fr[11],r[18],'*');
goto P_0c0488b0;
P_0c0488b0: /* original afbe, guest PC 0x0c0488b0 */
if(!s->budget--) { s->failed_pc=0x0c0488b0u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[11],r[18],'*');
goto P_0c048830;
P_0c0488b2: /* original f3b2, guest PC 0x0c0488b2 */
if(!s->budget--) { s->failed_pc=0x0c0488b2u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[11],r[18],'*');
goto P_0c0488b4;
P_0c0488b4: /* original afbc, guest PC 0x0c0488b4 */
if(!s->budget--) { s->failed_pc=0x0c0488b4u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[11],r[18],'*');
goto P_0c048830;
P_0c0488b6: /* original f3b2, guest PC 0x0c0488b6 */
if(!s->budget--) { s->failed_pc=0x0c0488b6u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[11],r[18],'*');
goto P_0c0488b8;
P_0c0488b8: /* original f332, guest PC 0x0c0488b8 */
if(!s->budget--) { s->failed_pc=0x0c0488b8u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c0488ba;
P_0c0488ba: /* original f332, guest PC 0x0c0488ba */
if(!s->budget--) { s->failed_pc=0x0c0488bau; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c0488bc;
P_0c0488bc: /* original f332, guest PC 0x0c0488bc */
if(!s->budget--) { s->failed_pc=0x0c0488bcu; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c0488be;
P_0c0488be: /* original afb7, guest PC 0x0c0488be */
if(!s->budget--) { s->failed_pc=0x0c0488beu; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
goto P_0c048830;
P_0c0488c0: /* original f332, guest PC 0x0c0488c0 */
if(!s->budget--) { s->failed_pc=0x0c0488c0u; return 0; }
fr[3]=vf3_fpu_binary(fr[3],fr[3],r[18],'*');
if(!vf3_matrix_family(0x0c0488c2u,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c0488c2u; return 0; } return 1;
unsupported: s->failed_pc=target; return 0;
}
static const uint32_t owned_pcs[]={
0x0c0487b6u,0x0c0487b8u,0x0c0487bau,0x0c0487bcu,0x0c0487beu,0x0c0487c0u,0x0c0487c2u,0x0c0487c4u,0x0c0487c6u,0x0c0487c8u,0x0c0487cau,0x0c0487ccu,0x0c0487ceu,0x0c0487d0u,0x0c0487d2u,0x0c0487d4u,
0x0c0487d6u,0x0c0487d8u,0x0c0487dau,0x0c0487dcu,0x0c0487deu,0x0c0487e0u,0x0c0487e2u,0x0c0487e4u,0x0c0487e6u,0x0c0487e8u,0x0c0487eau,0x0c0487ecu,0x0c0487eeu,0x0c0487f0u,0x0c0487f2u,0x0c0487f4u,
0x0c0487f6u,0x0c0487f8u,0x0c0487fau,0x0c0487fcu,0x0c0487feu,0x0c048800u,0x0c048802u,0x0c048804u,0x0c048806u,0x0c048808u,0x0c04880au,0x0c04880cu,0x0c04880eu,0x0c048810u,0x0c048812u,0x0c048814u,
0x0c048816u,0x0c048818u,0x0c04881au,0x0c04881cu,0x0c04881eu,0x0c048820u,0x0c048822u,0x0c048824u,0x0c048826u,0x0c048828u,0x0c04882au,0x0c04882cu,0x0c04882eu,0x0c048830u,0x0c048832u,0x0c048834u,
0x0c048836u,0x0c048838u,0x0c04883au,0x0c04883cu,0x0c04883eu,0x0c048840u,0x0c048842u,0x0c048844u,0x0c048846u,0x0c048848u,0x0c04884au,0x0c04884cu,0x0c04884eu,0x0c048850u,0x0c048852u,0x0c048854u,
0x0c048856u,0x0c048858u,0x0c04885au,0x0c04885cu,0x0c04885eu,0x0c048860u,0x0c048862u,0x0c048864u,0x0c048866u,0x0c048868u,0x0c04886au,0x0c04886cu,0x0c04886eu,0x0c048870u,0x0c048872u,0x0c048874u,
0x0c048876u,0x0c048878u,0x0c04887au,0x0c04887cu,0x0c048880u,0x0c048882u,0x0c048884u,0x0c048886u,0x0c048888u,0x0c04888au,0x0c04888cu,0x0c04888eu,0x0c048890u,0x0c048892u,0x0c048894u,0x0c048896u,
0x0c048898u,0x0c04889au,0x0c04889cu,0x0c04889eu,0x0c0488a0u,0x0c0488a2u,0x0c0488a4u,0x0c0488a6u,0x0c0488a8u,0x0c0488aau,0x0c0488acu,0x0c0488aeu,0x0c0488b0u,0x0c0488b2u,0x0c0488b4u,0x0c0488b6u,
0x0c0488b8u,0x0c0488bau,0x0c0488bcu,0x0c0488beu,0x0c0488c0u,
};
static const uint32_t claim_pcs[]={
0x0c048880u,0x0c048882u,0x0c048884u,0x0c048886u,0x0c048888u,0x0c04888au,0x0c04888cu,0x0c04888eu,0x0c048890u,0x0c048892u,0x0c048894u,0x0c048896u,0x0c048898u,0x0c04889au,0x0c04889cu,0x0c04889eu,
0x0c0488a0u,0x0c0488a2u,0x0c0488a4u,0x0c0488a6u,0x0c0488a8u,0x0c0488aau,0x0c0488acu,0x0c0488aeu,0x0c0488b0u,0x0c0488b2u,0x0c0488b4u,0x0c0488b6u,0x0c0488b8u,0x0c0488bau,0x0c0488bcu,0x0c0488beu,
0x0c0488c0u,
};
int vf3_display_light_recovery_contains(uint32_t pc) {
pc&=0x1fffffffu; unsigned lo=0,hi=sizeof(claim_pcs)/sizeof(claim_pcs[0]);
while(lo<hi) { unsigned mid=lo+(hi-lo)/2; if(claim_pcs[mid]<pc) lo=mid+1; else hi=mid; }
return lo<sizeof(claim_pcs)/sizeof(claim_pcs[0]) && claim_pcs[lo]==pc;
}
