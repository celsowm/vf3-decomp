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
int vf3_camera_mode23_recovery(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
uint32_t *r=s->v,*fr=r+21,*xf=r+37,target=entry,cond=0,tmp=0; uint64_t wide=0;
/* The code base is the mirror the code runs under: 0x0c, 0x8c or 0xac.  A call hands the callee the mirror it jumped to (the router masks the entry PC to 29 bits, which loses it); a direct entry falls back to the alias the caller left in the link register. */
uint32_t code_base=(vf3_matrix_call_alias_pc==(entry&0x1fffffffu))?vf3_matrix_call_alias:(((entry&0xff000000u)==0x8c000000u)?(((r[16]&0xff000000u)==0x0c000000u)?0x0c000000u:0x8c000000u):(entry&0xff000000u));
dispatch:
if(!s->budget--) goto unsupported;
switch(target&0x1fffffffu) {
case 0x0c0c8640u: goto P_0c0c8640;
case 0x0c0c8642u: goto P_0c0c8642;
case 0x0c0c8644u: goto P_0c0c8644;
case 0x0c0c8646u: goto P_0c0c8646;
case 0x0c0c8648u: goto P_0c0c8648;
case 0x0c0c864au: goto P_0c0c864a;
case 0x0c0c864cu: goto P_0c0c864c;
case 0x0c0c864eu: goto P_0c0c864e;
case 0x0c0c8650u: goto P_0c0c8650;
case 0x0c0c8652u: goto P_0c0c8652;
case 0x0c0c8654u: goto P_0c0c8654;
case 0x0c0c8656u: goto P_0c0c8656;
case 0x0c0c8658u: goto P_0c0c8658;
case 0x0c0c865au: goto P_0c0c865a;
case 0x0c0c865cu: goto P_0c0c865c;
case 0x0c0c865eu: goto P_0c0c865e;
case 0x0c0c8660u: goto P_0c0c8660;
case 0x0c0c8662u: goto P_0c0c8662;
case 0x0c0c8664u: goto P_0c0c8664;
case 0x0c0c8666u: goto P_0c0c8666;
case 0x0c0c8668u: goto P_0c0c8668;
case 0x0c0c866au: goto P_0c0c866a;
case 0x0c0c866cu: goto P_0c0c866c;
case 0x0c0c866eu: goto P_0c0c866e;
case 0x0c0c8670u: goto P_0c0c8670;
case 0x0c0c8672u: goto P_0c0c8672;
case 0x0c0c8674u: goto P_0c0c8674;
case 0x0c0c8676u: goto P_0c0c8676;
case 0x0c0c8678u: goto P_0c0c8678;
case 0x0c0c867au: goto P_0c0c867a;
case 0x0c0c867cu: goto P_0c0c867c;
case 0x0c0c867eu: goto P_0c0c867e;
case 0x0c0c8680u: goto P_0c0c8680;
case 0x0c0c8682u: goto P_0c0c8682;
case 0x0c0c8684u: goto P_0c0c8684;
case 0x0c0c8686u: goto P_0c0c8686;
case 0x0c0c8688u: goto P_0c0c8688;
case 0x0c0c868au: goto P_0c0c868a;
case 0x0c0c868cu: goto P_0c0c868c;
case 0x0c0c868eu: goto P_0c0c868e;
case 0x0c0c8690u: goto P_0c0c8690;
case 0x0c0c8692u: goto P_0c0c8692;
case 0x0c0c8694u: goto P_0c0c8694;
case 0x0c0c8696u: goto P_0c0c8696;
case 0x0c0c8698u: goto P_0c0c8698;
case 0x0c0c869au: goto P_0c0c869a;
case 0x0c0c869cu: goto P_0c0c869c;
case 0x0c0c869eu: goto P_0c0c869e;
case 0x0c0c86a0u: goto P_0c0c86a0;
case 0x0c0c86a2u: goto P_0c0c86a2;
case 0x0c0c86a4u: goto P_0c0c86a4;
case 0x0c0c86a6u: goto P_0c0c86a6;
case 0x0c0c86a8u: goto P_0c0c86a8;
case 0x0c0c86aau: goto P_0c0c86aa;
case 0x0c0c86acu: goto P_0c0c86ac;
case 0x0c0c86aeu: goto P_0c0c86ae;
case 0x0c0c86b0u: goto P_0c0c86b0;
case 0x0c0c86b2u: goto P_0c0c86b2;
case 0x0c0c86b4u: goto P_0c0c86b4;
case 0x0c0c86b6u: goto P_0c0c86b6;
case 0x0c0c86b8u: goto P_0c0c86b8;
case 0x0c0c86bau: goto P_0c0c86ba;
case 0x0c0c86bcu: goto P_0c0c86bc;
case 0x0c0c86beu: goto P_0c0c86be;
case 0x0c0c86c0u: goto P_0c0c86c0;
case 0x0c0c86c2u: goto P_0c0c86c2;
case 0x0c0c86c4u: goto P_0c0c86c4;
case 0x0c0c86c6u: goto P_0c0c86c6;
case 0x0c0c86c8u: goto P_0c0c86c8;
case 0x0c0c86cau: goto P_0c0c86ca;
case 0x0c0c86ccu: goto P_0c0c86cc;
case 0x0c0c86ceu: goto P_0c0c86ce;
case 0x0c0c86d0u: goto P_0c0c86d0;
case 0x0c0c86d2u: goto P_0c0c86d2;
case 0x0c0c86d4u: goto P_0c0c86d4;
case 0x0c0c86d6u: goto P_0c0c86d6;
case 0x0c0c86d8u: goto P_0c0c86d8;
default: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!s->lost_pc) s->lost_pc=target; if(!vf3_matrix_family(target,s,ram)) return 0; return 1;
}
P_0c0c8640: /* original 2fe6, guest PC 0x0c0c8640 */
if(!s->budget--) { s->failed_pc=0x0c0c8640u; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c0c8642;
P_0c0c8642: /* original d141, guest PC 0x0c0c8642 */
if(!s->budget--) { s->failed_pc=0x0c0c8642u; return 0; }
r[1]=read(ram,0x0c0c8748u,4);
goto P_0c0c8644;
P_0c0c8644: /* original 4f22, guest PC 0x0c0c8644 */
if(!s->budget--) { s->failed_pc=0x0c0c8644u; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c0c8646;
P_0c0c8646: /* original d33f, guest PC 0x0c0c8646 */
if(!s->budget--) { s->failed_pc=0x0c0c8646u; return 0; }
r[3]=read(ram,0x0c0c8744u,4);
goto P_0c0c8648;
P_0c0c8648: /* original 6212, guest PC 0x0c0c8648 */
if(!s->budget--) { s->failed_pc=0x0c0c8648u; return 0; }
tmp=read(ram,r[1],4);
r[2]=tmp;
goto P_0c0c864a;
P_0c0c864a: /* original d53d, guest PC 0x0c0c864a */
if(!s->budget--) { s->failed_pc=0x0c0c864au; return 0; }
r[5]=read(ram,0x0c0c8740u,4);
goto P_0c0c864c;
P_0c0c864c: /* original 7ff4, guest PC 0x0c0c864c */
if(!s->budget--) { s->failed_pc=0x0c0c864cu; return 0; }
r[15]+=0xfffffff4u;
goto P_0c0c864e;
P_0c0c864e: /* original 2238, guest PC 0x0c0c864e */
if(!s->budget--) { s->failed_pc=0x0c0c864eu; return 0; }
r[17]=(r[17]&~1u)|(((r[2]&r[3])==0)!=0);
goto P_0c0c8650;
P_0c0c8650: /* original 8b3f, guest PC 0x0c0c8650 */
if(!s->budget--) { s->failed_pc=0x0c0c8650u; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0c86d2; }
goto P_0c0c8652;
P_0c0c8652: /* original 8458, guest PC 0x0c0c8652 */
if(!s->budget--) { s->failed_pc=0x0c0c8652u; return 0; }
r[0]=(uint32_t)(int32_t)(int8_t)read(ram,r[5]+8,1);
goto P_0c0c8654;
P_0c0c8654: /* original 600c, guest PC 0x0c0c8654 */
if(!s->budget--) { s->failed_pc=0x0c0c8654u; return 0; }
r[0]=r[0]&255u;
goto P_0c0c8656;
P_0c0c8656: /* original 8807, guest PC 0x0c0c8656 */
if(!s->budget--) { s->failed_pc=0x0c0c8656u; return 0; }
r[17]=(r[17]&~1u)|((r[0]==0x00000007u)!=0);
goto P_0c0c8658;
P_0c0c8658: /* original 8b3b, guest PC 0x0c0c8658 */
if(!s->budget--) { s->failed_pc=0x0c0c8658u; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0c86d2; }
goto P_0c0c865a;
P_0c0c865a: /* original 9069, guest PC 0x0c0c865a */
if(!s->budget--) { s->failed_pc=0x0c0c865au; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c8730u,2);
goto P_0c0c865c;
P_0c0c865c: /* original 0e4e, guest PC 0x0c0c865c */
if(!s->budget--) { s->failed_pc=0x0c0c865cu; return 0; }
r[14]=read(ram,r[4]+r[0],4);
goto P_0c0c865e;
P_0c0c865e: /* original 7004, guest PC 0x0c0c865e */
if(!s->budget--) { s->failed_pc=0x0c0c865eu; return 0; }
r[0]+=0x00000004u;
goto P_0c0c8660;
P_0c0c8660: /* original 034e, guest PC 0x0c0c8660 */
if(!s->budget--) { s->failed_pc=0x0c0c8660u; return 0; }
r[3]=read(ram,r[4]+r[0],4);
goto P_0c0c8662;
P_0c0c8662: /* original 1f32, guest PC 0x0c0c8662 */
if(!s->budget--) { s->failed_pc=0x0c0c8662u; return 0; }
write(ram,r[15]+8,r[3],4);
goto P_0c0c8664;
P_0c0c8664: /* original 9065, guest PC 0x0c0c8664 */
if(!s->budget--) { s->failed_pc=0x0c0c8664u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c8732u,2);
goto P_0c0c8666;
P_0c0c8666: /* original 024c, guest PC 0x0c0c8666 */
if(!s->budget--) { s->failed_pc=0x0c0c8666u; return 0; }
r[2]=(uint32_t)(int32_t)(int8_t)read(ram,r[4]+r[0],1);
goto P_0c0c8668;
P_0c0c8668: /* original 2f22, guest PC 0x0c0c8668 */
if(!s->budget--) { s->failed_pc=0x0c0c8668u; return 0; }
write(ram,r[15],r[2],4);
goto P_0c0c866a;
P_0c0c866a: /* original 6342, guest PC 0x0c0c866a */
if(!s->budget--) { s->failed_pc=0x0c0c866au; return 0; }
tmp=read(ram,r[4],4);
r[3]=tmp;
goto P_0c0c866c;
P_0c0c866c: /* original 1f31, guest PC 0x0c0c866c */
if(!s->budget--) { s->failed_pc=0x0c0c866cu; return 0; }
write(ram,r[15]+4,r[3],4);
goto P_0c0c866e;
P_0c0c866e: /* original 8459, guest PC 0x0c0c866e */
if(!s->budget--) { s->failed_pc=0x0c0c866eu; return 0; }
r[0]=(uint32_t)(int32_t)(int8_t)read(ram,r[5]+9,1);
goto P_0c0c8670;
P_0c0c8670: /* original 600c, guest PC 0x0c0c8670 */
if(!s->budget--) { s->failed_pc=0x0c0c8670u; return 0; }
r[0]=r[0]&255u;
goto P_0c0c8672;
P_0c0c8672: /* original 880b, guest PC 0x0c0c8672 */
if(!s->budget--) { s->failed_pc=0x0c0c8672u; return 0; }
r[17]=(r[17]&~1u)|((r[0]==0x0000000bu)!=0);
goto P_0c0c8674;
P_0c0c8674: /* original 8924, guest PC 0x0c0c8674 */
if(!s->budget--) { s->failed_pc=0x0c0c8674u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0c86c0; }
goto P_0c0c8676;
P_0c0c8676: /* original 905d, guest PC 0x0c0c8676 */
if(!s->budget--) { s->failed_pc=0x0c0c8676u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c8734u,2);
goto P_0c0c8678;
P_0c0c8678: /* original 055e, guest PC 0x0c0c8678 */
if(!s->budget--) { s->failed_pc=0x0c0c8678u; return 0; }
r[5]=read(ram,r[5]+r[0],4);
goto P_0c0c867a;
P_0c0c867a: /* original 84e4, guest PC 0x0c0c867a */
if(!s->budget--) { s->failed_pc=0x0c0c867au; return 0; }
r[0]=(uint32_t)(int32_t)(int8_t)read(ram,r[14]+4,1);
goto P_0c0c867c;
P_0c0c867c: /* original 2008, guest PC 0x0c0c867c */
if(!s->budget--) { s->failed_pc=0x0c0c867cu; return 0; }
r[17]=(r[17]&~1u)|(((r[0]&r[0])==0)!=0);
goto P_0c0c867e;
P_0c0c867e: /* original 8b04, guest PC 0x0c0c867e */
if(!s->budget--) { s->failed_pc=0x0c0c867eu; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0c868a; }
goto P_0c0c8680;
P_0c0c8680: /* original d232, guest PC 0x0c0c8680 */
if(!s->budget--) { s->failed_pc=0x0c0c8680u; return 0; }
r[2]=read(ram,0x0c0c874cu,4);
goto P_0c0c8682;
P_0c0c8682: /* original 2528, guest PC 0x0c0c8682 */
if(!s->budget--) { s->failed_pc=0x0c0c8682u; return 0; }
r[17]=(r[17]&~1u)|(((r[5]&r[2])==0)!=0);
goto P_0c0c8684;
P_0c0c8684: /* original 891c, guest PC 0x0c0c8684 */
if(!s->budget--) { s->failed_pc=0x0c0c8684u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0c86c0; }
goto P_0c0c8686;
P_0c0c8686: /* original a003, guest PC 0x0c0c8686 */
if(!s->budget--) { s->failed_pc=0x0c0c8686u; return 0; }
goto P_0c0c8690;
P_0c0c8688: /* original 0009, guest PC 0x0c0c8688 */
if(!s->budget--) { s->failed_pc=0x0c0c8688u; return 0; }
goto P_0c0c868a;
P_0c0c868a: /* original d131, guest PC 0x0c0c868a */
if(!s->budget--) { s->failed_pc=0x0c0c868au; return 0; }
r[1]=read(ram,0x0c0c8750u,4);
goto P_0c0c868c;
P_0c0c868c: /* original 2518, guest PC 0x0c0c868c */
if(!s->budget--) { s->failed_pc=0x0c0c868cu; return 0; }
r[17]=(r[17]&~1u)|(((r[5]&r[1])==0)!=0);
goto P_0c0c868e;
P_0c0c868e: /* original 8917, guest PC 0x0c0c868e */
if(!s->budget--) { s->failed_pc=0x0c0c868eu; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0c86c0; }
goto P_0c0c8690;
P_0c0c8690: /* original 63f2, guest PC 0x0c0c8690 */
if(!s->budget--) { s->failed_pc=0x0c0c8690u; return 0; }
tmp=read(ram,r[15],4);
r[3]=tmp;
goto P_0c0c8692;
P_0c0c8692: /* original 7301, guest PC 0x0c0c8692 */
if(!s->budget--) { s->failed_pc=0x0c0c8692u; return 0; }
r[3]+=0x00000001u;
goto P_0c0c8694;
P_0c0c8694: /* original 2f32, guest PC 0x0c0c8694 */
if(!s->budget--) { s->failed_pc=0x0c0c8694u; return 0; }
write(ram,r[15],r[3],4);
goto P_0c0c8696;
P_0c0c8696: /* original e304, guest PC 0x0c0c8696 */
if(!s->budget--) { s->failed_pc=0x0c0c8696u; return 0; }
r[3]=0x00000004u;
goto P_0c0c8698;
P_0c0c8698: /* original d22e, guest PC 0x0c0c8698 */
if(!s->budget--) { s->failed_pc=0x0c0c8698u; return 0; }
r[2]=read(ram,0x0c0c8754u,4);
goto P_0c0c869a;
P_0c0c869a: /* original 51f1, guest PC 0x0c0c869a */
if(!s->budget--) { s->failed_pc=0x0c0c869au; return 0; }
r[1]=read(ram,r[15]+4,4);
goto P_0c0c869c;
P_0c0c869c: /* original 2129, guest PC 0x0c0c869c */
if(!s->budget--) { s->failed_pc=0x0c0c869cu; return 0; }
r[1]&=r[2];
goto P_0c0c869e;
P_0c0c869e: /* original 1f11, guest PC 0x0c0c869e */
if(!s->budget--) { s->failed_pc=0x0c0c869eu; return 0; }
write(ram,r[15]+4,r[1],4);
goto P_0c0c86a0;
P_0c0c86a0: /* original 60f2, guest PC 0x0c0c86a0 */
if(!s->budget--) { s->failed_pc=0x0c0c86a0u; return 0; }
tmp=read(ram,r[15],4);
r[0]=tmp;
goto P_0c0c86a2;
P_0c0c86a2: /* original 3033, guest PC 0x0c0c86a2 */
if(!s->budget--) { s->failed_pc=0x0c0c86a2u; return 0; }
r[17]=(r[17]&~1u)|(((int32_t)r[0]>=(int32_t)r[3])!=0);
goto P_0c0c86a4;
P_0c0c86a4: /* original 8b09, guest PC 0x0c0c86a4 */
if(!s->budget--) { s->failed_pc=0x0c0c86a4u; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0c86ba; }
goto P_0c0c86a6;
P_0c0c86a6: /* original 9046, guest PC 0x0c0c86a6 */
if(!s->budget--) { s->failed_pc=0x0c0c86a6u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c8736u,2);
goto P_0c0c86a8;
P_0c0c86a8: /* original e102, guest PC 0x0c0c86a8 */
if(!s->budget--) { s->failed_pc=0x0c0c86a8u; return 0; }
r[1]=0x00000002u;
goto P_0c0c86aa;
P_0c0c86aa: /* original e300, guest PC 0x0c0c86aa */
if(!s->budget--) { s->failed_pc=0x0c0c86aau; return 0; }
r[3]=0x00000000u;
goto P_0c0c86ac;
P_0c0c86ac: /* original 0414, guest PC 0x0c0c86ac */
if(!s->budget--) { s->failed_pc=0x0c0c86acu; return 0; }
write(ram,r[4]+r[0],r[1],1);
goto P_0c0c86ae;
P_0c0c86ae: /* original 9040, guest PC 0x0c0c86ae */
if(!s->budget--) { s->failed_pc=0x0c0c86aeu; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c8732u,2);
goto P_0c0c86b0;
P_0c0c86b0: /* original 0434, guest PC 0x0c0c86b0 */
if(!s->budget--) { s->failed_pc=0x0c0c86b0u; return 0; }
write(ram,r[4]+r[0],r[3],1);
goto P_0c0c86b2;
P_0c0c86b2: /* original 62f2, guest PC 0x0c0c86b2 */
if(!s->budget--) { s->failed_pc=0x0c0c86b2u; return 0; }
tmp=read(ram,r[15],4);
r[2]=tmp;
goto P_0c0c86b4;
P_0c0c86b4: /* original 72ff, guest PC 0x0c0c86b4 */
if(!s->budget--) { s->failed_pc=0x0c0c86b4u; return 0; }
r[2]+=0xffffffffu;
goto P_0c0c86b6;
P_0c0c86b6: /* original a003, guest PC 0x0c0c86b6 */
if(!s->budget--) { s->failed_pc=0x0c0c86b6u; return 0; }
write(ram,r[15],r[2],4);
goto P_0c0c86c0;
P_0c0c86b8: /* original 2f22, guest PC 0x0c0c86b8 */
if(!s->budget--) { s->failed_pc=0x0c0c86b8u; return 0; }
write(ram,r[15],r[2],4);
goto P_0c0c86ba;
P_0c0c86ba: /* original 903a, guest PC 0x0c0c86ba */
if(!s->budget--) { s->failed_pc=0x0c0c86bau; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c8732u,2);
goto P_0c0c86bc;
P_0c0c86bc: /* original 61f2, guest PC 0x0c0c86bc */
if(!s->budget--) { s->failed_pc=0x0c0c86bcu; return 0; }
tmp=read(ram,r[15],4);
r[1]=tmp;
goto P_0c0c86be;
P_0c0c86be: /* original 0414, guest PC 0x0c0c86be */
if(!s->budget--) { s->failed_pc=0x0c0c86beu; return 0; }
write(ram,r[4]+r[0],r[1],1);
goto P_0c0c86c0;
P_0c0c86c0: /* original 63f3, guest PC 0x0c0c86c0 */
if(!s->budget--) { s->failed_pc=0x0c0c86c0u; return 0; }
r[3]=r[15];
goto P_0c0c86c2;
P_0c0c86c2: /* original 7304, guest PC 0x0c0c86c2 */
if(!s->budget--) { s->failed_pc=0x0c0c86c2u; return 0; }
r[3]+=0x00000004u;
goto P_0c0c86c4;
P_0c0c86c4: /* original 2f36, guest PC 0x0c0c86c4 */
if(!s->budget--) { s->failed_pc=0x0c0c86c4u; return 0; }
tmp=r[3]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c0c86c6;
P_0c0c86c6: /* original 56f3, guest PC 0x0c0c86c6 */
if(!s->budget--) { s->failed_pc=0x0c0c86c6u; return 0; }
r[6]=read(ram,r[15]+12,4);
goto P_0c0c86c8;
P_0c0c86c8: /* original 67f3, guest PC 0x0c0c86c8 */
if(!s->budget--) { s->failed_pc=0x0c0c86c8u; return 0; }
r[7]=r[15];
goto P_0c0c86ca;
P_0c0c86ca: /* original 7704, guest PC 0x0c0c86ca */
if(!s->budget--) { s->failed_pc=0x0c0c86cau; return 0; }
r[7]+=0x00000004u;
goto P_0c0c86cc;
P_0c0c86cc: /* original b005, guest PC 0x0c0c86cc */
if(!s->budget--) { s->failed_pc=0x0c0c86ccu; return 0; }
target=code_base|0x0c0c86dau; r[16]=code_base|0x0c0c86d0u;
r[5]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0c86d0u) { target=s->pc; goto dispatch; }
goto P_0c0c86d0;
P_0c0c86ce: /* original 65e3, guest PC 0x0c0c86ce */
if(!s->budget--) { s->failed_pc=0x0c0c86ceu; return 0; }
r[5]=r[14];
goto P_0c0c86d0;
P_0c0c86d0: /* original 7f04, guest PC 0x0c0c86d0 */
if(!s->budget--) { s->failed_pc=0x0c0c86d0u; return 0; }
r[15]+=0x00000004u;
goto P_0c0c86d2;
P_0c0c86d2: /* original 7f0c, guest PC 0x0c0c86d2 */
if(!s->budget--) { s->failed_pc=0x0c0c86d2u; return 0; }
r[15]+=0x0000000cu;
goto P_0c0c86d4;
P_0c0c86d4: /* original 4f26, guest PC 0x0c0c86d4 */
if(!s->budget--) { s->failed_pc=0x0c0c86d4u; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c0c86d6;
P_0c0c86d6: /* original 000b, guest PC 0x0c0c86d6 */
if(!s->budget--) { s->failed_pc=0x0c0c86d6u; return 0; }
target=r[16];
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
s->pc=target; return ram->oob==0;
P_0c0c86d8: /* original 6ef6, guest PC 0x0c0c86d8 */
if(!s->budget--) { s->failed_pc=0x0c0c86d8u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
if(!vf3_matrix_family(0x0c0c86dau,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c0c86dau; return 0; } return 1;
unsupported: s->failed_pc=target; return 0;
}
static const uint32_t owned_pcs[]={
0x0c0c8640u,0x0c0c8642u,0x0c0c8644u,0x0c0c8646u,0x0c0c8648u,0x0c0c864au,0x0c0c864cu,0x0c0c864eu,0x0c0c8650u,0x0c0c8652u,0x0c0c8654u,0x0c0c8656u,0x0c0c8658u,0x0c0c865au,0x0c0c865cu,0x0c0c865eu,
0x0c0c8660u,0x0c0c8662u,0x0c0c8664u,0x0c0c8666u,0x0c0c8668u,0x0c0c866au,0x0c0c866cu,0x0c0c866eu,0x0c0c8670u,0x0c0c8672u,0x0c0c8674u,0x0c0c8676u,0x0c0c8678u,0x0c0c867au,0x0c0c867cu,0x0c0c867eu,
0x0c0c8680u,0x0c0c8682u,0x0c0c8684u,0x0c0c8686u,0x0c0c8688u,0x0c0c868au,0x0c0c868cu,0x0c0c868eu,0x0c0c8690u,0x0c0c8692u,0x0c0c8694u,0x0c0c8696u,0x0c0c8698u,0x0c0c869au,0x0c0c869cu,0x0c0c869eu,
0x0c0c86a0u,0x0c0c86a2u,0x0c0c86a4u,0x0c0c86a6u,0x0c0c86a8u,0x0c0c86aau,0x0c0c86acu,0x0c0c86aeu,0x0c0c86b0u,0x0c0c86b2u,0x0c0c86b4u,0x0c0c86b6u,0x0c0c86b8u,0x0c0c86bau,0x0c0c86bcu,0x0c0c86beu,
0x0c0c86c0u,0x0c0c86c2u,0x0c0c86c4u,0x0c0c86c6u,0x0c0c86c8u,0x0c0c86cau,0x0c0c86ccu,0x0c0c86ceu,0x0c0c86d0u,0x0c0c86d2u,0x0c0c86d4u,0x0c0c86d6u,0x0c0c86d8u,
};
static const uint32_t claim_pcs[]={
0x0c0c8640u,0x0c0c8642u,
};
int vf3_camera_mode23_recovery_contains(uint32_t pc) {
pc&=0x1fffffffu; unsigned lo=0,hi=sizeof(claim_pcs)/sizeof(claim_pcs[0]);
while(lo<hi) { unsigned mid=lo+(hi-lo)/2; if(claim_pcs[mid]<pc) lo=mid+1; else hi=mid; }
return lo<sizeof(claim_pcs)/sizeof(claim_pcs[0]) && claim_pcs[lo]==pc;
}
