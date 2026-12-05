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
int vf3_display_clip_recovery(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
uint32_t *r=s->v,*fr=r+21,*xf=r+37,target=entry,cond=0,tmp=0; uint64_t wide=0;
/* The code base is the mirror the code runs under: 0x0c, 0x8c or 0xac.  A call hands the callee the mirror it jumped to (the router masks the entry PC to 29 bits, which loses it); a direct entry falls back to the alias the caller left in the link register. */
uint32_t code_base=(vf3_matrix_call_alias_pc==(entry&0x1fffffffu))?vf3_matrix_call_alias:(((entry&0xff000000u)==0x8c000000u)?(((r[16]&0xff000000u)==0x0c000000u)?0x0c000000u:0x8c000000u):(entry&0xff000000u));
dispatch:
if(!s->budget--) goto unsupported;
switch(target&0x1fffffffu) {
case 0x0c049468u: goto P_0c049468;
case 0x0c04946au: goto P_0c04946a;
case 0x0c04946cu: goto P_0c04946c;
case 0x0c04946eu: goto P_0c04946e;
case 0x0c049470u: goto P_0c049470;
case 0x0c049472u: goto P_0c049472;
case 0x0c049474u: goto P_0c049474;
case 0x0c049476u: goto P_0c049476;
case 0x0c049478u: goto P_0c049478;
case 0x0c04947au: goto P_0c04947a;
case 0x0c04947cu: goto P_0c04947c;
case 0x0c04947eu: goto P_0c04947e;
case 0x0c049480u: goto P_0c049480;
case 0x0c049482u: goto P_0c049482;
case 0x0c049484u: goto P_0c049484;
case 0x0c049486u: goto P_0c049486;
case 0x0c049488u: goto P_0c049488;
case 0x0c04948au: goto P_0c04948a;
case 0x0c04948cu: goto P_0c04948c;
case 0x0c04948eu: goto P_0c04948e;
case 0x0c049490u: goto P_0c049490;
case 0x0c049492u: goto P_0c049492;
case 0x0c049494u: goto P_0c049494;
case 0x0c049496u: goto P_0c049496;
case 0x0c049498u: goto P_0c049498;
case 0x0c04949au: goto P_0c04949a;
case 0x0c04949cu: goto P_0c04949c;
case 0x0c04949eu: goto P_0c04949e;
case 0x0c0494a0u: goto P_0c0494a0;
case 0x0c0494a2u: goto P_0c0494a2;
case 0x0c0494a4u: goto P_0c0494a4;
case 0x0c0494a6u: goto P_0c0494a6;
case 0x0c0494a8u: goto P_0c0494a8;
case 0x0c0494aau: goto P_0c0494aa;
case 0x0c0494acu: goto P_0c0494ac;
case 0x0c0494aeu: goto P_0c0494ae;
case 0x0c0494b0u: goto P_0c0494b0;
case 0x0c0494b2u: goto P_0c0494b2;
case 0x0c0494b4u: goto P_0c0494b4;
case 0x0c0494b6u: goto P_0c0494b6;
case 0x0c0494b8u: goto P_0c0494b8;
case 0x0c0494bau: goto P_0c0494ba;
case 0x0c0494bcu: goto P_0c0494bc;
case 0x0c0494beu: goto P_0c0494be;
case 0x0c0494c0u: goto P_0c0494c0;
case 0x0c0494c2u: goto P_0c0494c2;
case 0x0c0494c4u: goto P_0c0494c4;
case 0x0c0494c6u: goto P_0c0494c6;
case 0x0c0494c8u: goto P_0c0494c8;
case 0x0c0494cau: goto P_0c0494ca;
case 0x0c0494ccu: goto P_0c0494cc;
case 0x0c0494ceu: goto P_0c0494ce;
case 0x0c0494d0u: goto P_0c0494d0;
case 0x0c0494d2u: goto P_0c0494d2;
case 0x0c0494d4u: goto P_0c0494d4;
case 0x0c0494d6u: goto P_0c0494d6;
case 0x0c0494d8u: goto P_0c0494d8;
case 0x0c0494dau: goto P_0c0494da;
case 0x0c0494dcu: goto P_0c0494dc;
case 0x0c0494deu: goto P_0c0494de;
case 0x0c0494e0u: goto P_0c0494e0;
case 0x0c0494e2u: goto P_0c0494e2;
case 0x0c0494e4u: goto P_0c0494e4;
case 0x0c0494e6u: goto P_0c0494e6;
case 0x0c0494e8u: goto P_0c0494e8;
case 0x0c0494eau: goto P_0c0494ea;
case 0x0c0494ecu: goto P_0c0494ec;
case 0x0c0494eeu: goto P_0c0494ee;
case 0x0c0494f0u: goto P_0c0494f0;
case 0x0c0494f2u: goto P_0c0494f2;
case 0x0c0494f4u: goto P_0c0494f4;
case 0x0c0494f6u: goto P_0c0494f6;
case 0x0c0494f8u: goto P_0c0494f8;
case 0x0c0494fau: goto P_0c0494fa;
case 0x0c0494fcu: goto P_0c0494fc;
case 0x0c0494feu: goto P_0c0494fe;
case 0x0c049500u: goto P_0c049500;
case 0x0c049502u: goto P_0c049502;
case 0x0c049504u: goto P_0c049504;
case 0x0c049506u: goto P_0c049506;
case 0x0c049508u: goto P_0c049508;
case 0x0c04950au: goto P_0c04950a;
case 0x0c04950cu: goto P_0c04950c;
case 0x0c04950eu: goto P_0c04950e;
case 0x0c049510u: goto P_0c049510;
case 0x0c049512u: goto P_0c049512;
case 0x0c049514u: goto P_0c049514;
case 0x0c049516u: goto P_0c049516;
case 0x0c049518u: goto P_0c049518;
case 0x0c04951au: goto P_0c04951a;
case 0x0c04951cu: goto P_0c04951c;
case 0x0c04951eu: goto P_0c04951e;
case 0x0c049520u: goto P_0c049520;
case 0x0c049522u: goto P_0c049522;
case 0x0c049524u: goto P_0c049524;
case 0x0c049526u: goto P_0c049526;
case 0x0c049528u: goto P_0c049528;
case 0x0c04952au: goto P_0c04952a;
case 0x0c04952cu: goto P_0c04952c;
case 0x0c04952eu: goto P_0c04952e;
case 0x0c049530u: goto P_0c049530;
case 0x0c049532u: goto P_0c049532;
case 0x0c049534u: goto P_0c049534;
case 0x0c049536u: goto P_0c049536;
case 0x0c049538u: goto P_0c049538;
case 0x0c04953au: goto P_0c04953a;
case 0x0c04953cu: goto P_0c04953c;
case 0x0c04953eu: goto P_0c04953e;
case 0x0c049540u: goto P_0c049540;
case 0x0c049542u: goto P_0c049542;
case 0x0c049544u: goto P_0c049544;
case 0x0c049546u: goto P_0c049546;
case 0x0c049548u: goto P_0c049548;
case 0x0c04954au: goto P_0c04954a;
case 0x0c04954cu: goto P_0c04954c;
case 0x0c04954eu: goto P_0c04954e;
case 0x0c049550u: goto P_0c049550;
case 0x0c049552u: goto P_0c049552;
case 0x0c049554u: goto P_0c049554;
case 0x0c049556u: goto P_0c049556;
case 0x0c049558u: goto P_0c049558;
case 0x0c04955au: goto P_0c04955a;
case 0x0c04955cu: goto P_0c04955c;
case 0x0c04955eu: goto P_0c04955e;
case 0x0c049560u: goto P_0c049560;
case 0x0c049562u: goto P_0c049562;
case 0x0c049564u: goto P_0c049564;
case 0x0c049566u: goto P_0c049566;
case 0x0c049568u: goto P_0c049568;
case 0x0c04956au: goto P_0c04956a;
case 0x0c04956cu: goto P_0c04956c;
case 0x0c04956eu: goto P_0c04956e;
case 0x0c049570u: goto P_0c049570;
case 0x0c049572u: goto P_0c049572;
case 0x0c049574u: goto P_0c049574;
case 0x0c049576u: goto P_0c049576;
case 0x0c049578u: goto P_0c049578;
case 0x0c04957au: goto P_0c04957a;
case 0x0c04957cu: goto P_0c04957c;
case 0x0c04957eu: goto P_0c04957e;
case 0x0c049580u: goto P_0c049580;
case 0x0c049582u: goto P_0c049582;
case 0x0c049584u: goto P_0c049584;
case 0x0c049586u: goto P_0c049586;
case 0x0c049588u: goto P_0c049588;
case 0x0c04958au: goto P_0c04958a;
case 0x0c04958cu: goto P_0c04958c;
case 0x0c04958eu: goto P_0c04958e;
case 0x0c049590u: goto P_0c049590;
case 0x0c049592u: goto P_0c049592;
case 0x0c049594u: goto P_0c049594;
case 0x0c049596u: goto P_0c049596;
case 0x0c049598u: goto P_0c049598;
case 0x0c04959au: goto P_0c04959a;
case 0x0c04959cu: goto P_0c04959c;
case 0x0c04959eu: goto P_0c04959e;
case 0x0c0495a0u: goto P_0c0495a0;
case 0x0c0495a2u: goto P_0c0495a2;
case 0x0c0495a4u: goto P_0c0495a4;
case 0x0c0495a6u: goto P_0c0495a6;
case 0x0c0495a8u: goto P_0c0495a8;
case 0x0c0495aau: goto P_0c0495aa;
case 0x0c0495acu: goto P_0c0495ac;
case 0x0c0495aeu: goto P_0c0495ae;
case 0x0c0495b0u: goto P_0c0495b0;
case 0x0c0495b2u: goto P_0c0495b2;
case 0x0c0495b4u: goto P_0c0495b4;
case 0x0c0495b6u: goto P_0c0495b6;
case 0x0c0495b8u: goto P_0c0495b8;
case 0x0c0495bau: goto P_0c0495ba;
case 0x0c0495bcu: goto P_0c0495bc;
case 0x0c0495beu: goto P_0c0495be;
case 0x0c0495c0u: goto P_0c0495c0;
case 0x0c0495c2u: goto P_0c0495c2;
case 0x0c0495c4u: goto P_0c0495c4;
case 0x0c0495c6u: goto P_0c0495c6;
case 0x0c0495c8u: goto P_0c0495c8;
case 0x0c0495cau: goto P_0c0495ca;
case 0x0c0495ccu: goto P_0c0495cc;
case 0x0c0495ceu: goto P_0c0495ce;
case 0x0c0495d0u: goto P_0c0495d0;
case 0x0c0495d2u: goto P_0c0495d2;
case 0x0c0495d4u: goto P_0c0495d4;
case 0x0c0495d6u: goto P_0c0495d6;
case 0x0c0495d8u: goto P_0c0495d8;
case 0x0c0495dau: goto P_0c0495da;
case 0x0c0495dcu: goto P_0c0495dc;
case 0x0c0495deu: goto P_0c0495de;
case 0x0c0495e0u: goto P_0c0495e0;
case 0x0c0495e2u: goto P_0c0495e2;
case 0x0c0495e4u: goto P_0c0495e4;
case 0x0c0495e6u: goto P_0c0495e6;
case 0x0c0495e8u: goto P_0c0495e8;
case 0x0c0495eau: goto P_0c0495ea;
case 0x0c0495ecu: goto P_0c0495ec;
default: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!s->lost_pc) s->lost_pc=target; if(!vf3_matrix_family(target,s,ram)) return 0; return 1;
}
P_0c049468: /* original eb00, guest PC 0x0c049468 */
if(!s->budget--) { s->failed_pc=0x0c049468u; return 0; }
r[11]=0x00000000u;
goto P_0c04946a;
P_0c04946a: /* original b0c9, guest PC 0x0c04946a */
if(!s->budget--) { s->failed_pc=0x0c04946au; return 0; }
target=code_base|0x0c049600u; r[16]=code_base|0x0c04946eu;
r[9]=0x00000000u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c04946eu) { target=s->pc; goto dispatch; }
goto P_0c04946e;
P_0c04946c: /* original e900, guest PC 0x0c04946c */
if(!s->budget--) { s->failed_pc=0x0c04946cu; return 0; }
r[9]=0x00000000u;
goto P_0c04946e;
P_0c04946e: /* original 8d11, guest PC 0x0c04946e */
if(!s->budget--) { s->failed_pc=0x0c04946eu; return 0; }
cond=r[17]&1u;
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
if(cond) { goto P_0c049494; }
goto P_0c049472;
P_0c049470: /* original 4924, guest PC 0x0c049470 */
if(!s->budget--) { s->failed_pc=0x0c049470u; return 0; }
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
goto P_0c049472;
P_0c049472: /* original b145, guest PC 0x0c049472 */
if(!s->budget--) { s->failed_pc=0x0c049472u; return 0; }
target=code_base|0x0c049700u; r[16]=code_base|0x0c049476u;
r[11]+=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049476u) { target=s->pc; goto dispatch; }
goto P_0c049476;
P_0c049474: /* original 7b01, guest PC 0x0c049474 */
if(!s->budget--) { s->failed_pc=0x0c049474u; return 0; }
r[11]+=0x00000001u;
goto P_0c049476;
P_0c049476: /* original b0c3, guest PC 0x0c049476 */
if(!s->budget--) { s->failed_pc=0x0c049476u; return 0; }
target=code_base|0x0c049600u; r[16]=code_base|0x0c04947au;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c04947au) { target=s->pc; goto dispatch; }
goto P_0c04947a;
P_0c049478: /* original 0009, guest PC 0x0c049478 */
if(!s->budget--) { s->failed_pc=0x0c049478u; return 0; }
goto P_0c04947a;
P_0c04947a: /* original 8d25, guest PC 0x0c04947a */
if(!s->budget--) { s->failed_pc=0x0c04947au; return 0; }
cond=r[17]&1u;
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
if(cond) { goto P_0c0494c8; }
goto P_0c04947e;
P_0c04947c: /* original 4924, guest PC 0x0c04947c */
if(!s->budget--) { s->failed_pc=0x0c04947cu; return 0; }
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
goto P_0c04947e;
P_0c04947e: /* original b13f, guest PC 0x0c04947e */
if(!s->budget--) { s->failed_pc=0x0c04947eu; return 0; }
target=code_base|0x0c049700u; r[16]=code_base|0x0c049482u;
r[11]+=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049482u) { target=s->pc; goto dispatch; }
goto P_0c049482;
P_0c049480: /* original 7b01, guest PC 0x0c049480 */
if(!s->budget--) { s->failed_pc=0x0c049480u; return 0; }
r[11]+=0x00000001u;
goto P_0c049482;
P_0c049482: /* original b0bd, guest PC 0x0c049482 */
if(!s->budget--) { s->failed_pc=0x0c049482u; return 0; }
target=code_base|0x0c049600u; r[16]=code_base|0x0c049486u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049486u) { target=s->pc; goto dispatch; }
goto P_0c049486;
P_0c049484: /* original 0009, guest PC 0x0c049484 */
if(!s->budget--) { s->failed_pc=0x0c049484u; return 0; }
goto P_0c049486;
P_0c049486: /* original 8d3a, guest PC 0x0c049486 */
if(!s->budget--) { s->failed_pc=0x0c049486u; return 0; }
cond=r[17]&1u;
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
if(cond) { goto P_0c0494fe; }
goto P_0c04948a;
P_0c049488: /* original 4924, guest PC 0x0c049488 */
if(!s->budget--) { s->failed_pc=0x0c049488u; return 0; }
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
goto P_0c04948a;
P_0c04948a: /* original b139, guest PC 0x0c04948a */
if(!s->budget--) { s->failed_pc=0x0c04948au; return 0; }
target=code_base|0x0c049700u; r[16]=code_base|0x0c04948eu;
r[11]+=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c04948eu) { target=s->pc; goto dispatch; }
goto P_0c04948e;
P_0c04948c: /* original 7b01, guest PC 0x0c04948c */
if(!s->budget--) { s->failed_pc=0x0c04948cu; return 0; }
r[11]+=0x00000001u;
goto P_0c04948e;
P_0c04948e: /* original 8bf8, guest PC 0x0c04948e */
if(!s->budget--) { s->failed_pc=0x0c04948eu; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c049482; }
goto P_0c049490;
P_0c049490: /* original a00c, guest PC 0x0c049490 */
if(!s->budget--) { s->failed_pc=0x0c049490u; return 0; }
goto P_0c0494ac;
P_0c049492: /* original 0009, guest PC 0x0c049492 */
if(!s->budget--) { s->failed_pc=0x0c049492u; return 0; }
goto P_0c049494;
P_0c049494: /* original 4310, guest PC 0x0c049494 */
if(!s->budget--) { s->failed_pc=0x0c049494u; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c049496;
P_0c049496: /* original 7b01, guest PC 0x0c049496 */
if(!s->budget--) { s->failed_pc=0x0c049496u; return 0; }
r[11]+=0x00000001u;
goto P_0c049498;
P_0c049498: /* original b0b2, guest PC 0x0c049498 */
if(!s->budget--) { s->failed_pc=0x0c049498u; return 0; }
target=code_base|0x0c049600u; r[16]=code_base|0x0c04949cu;
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c04949cu) { target=s->pc; goto dispatch; }
goto P_0c04949c;
P_0c04949a: /* original 4310, guest PC 0x0c04949a */
if(!s->budget--) { s->failed_pc=0x0c04949au; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c04949c;
P_0c04949c: /* original 8f20, guest PC 0x0c04949c */
if(!s->budget--) { s->failed_pc=0x0c04949cu; return 0; }
cond=r[17]&1u;
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
if(!cond) { goto P_0c0494e0; }
goto P_0c0494a0;
P_0c04949e: /* original 4924, guest PC 0x0c04949e */
if(!s->budget--) { s->failed_pc=0x0c04949eu; return 0; }
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
goto P_0c0494a0;
P_0c0494a0: /* original b0ae, guest PC 0x0c0494a0 */
if(!s->budget--) { s->failed_pc=0x0c0494a0u; return 0; }
target=code_base|0x0c049600u; r[16]=code_base|0x0c0494a4u;
r[11]+=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0494a4u) { target=s->pc; goto dispatch; }
goto P_0c0494a4;
P_0c0494a2: /* original 7b01, guest PC 0x0c0494a2 */
if(!s->budget--) { s->failed_pc=0x0c0494a2u; return 0; }
r[11]+=0x00000001u;
goto P_0c0494a4;
P_0c0494a4: /* original 8f2b, guest PC 0x0c0494a4 */
if(!s->budget--) { s->failed_pc=0x0c0494a4u; return 0; }
cond=r[17]&1u;
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
if(!cond) { goto P_0c0494fe; }
goto P_0c0494a8;
P_0c0494a6: /* original 4924, guest PC 0x0c0494a6 */
if(!s->budget--) { s->failed_pc=0x0c0494a6u; return 0; }
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
goto P_0c0494a8;
P_0c0494a8: /* original 4310, guest PC 0x0c0494a8 */
if(!s->budget--) { s->failed_pc=0x0c0494a8u; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c0494aa;
P_0c0494aa: /* original 8bf9, guest PC 0x0c0494aa */
if(!s->budget--) { s->failed_pc=0x0c0494aau; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0494a0; }
goto P_0c0494ac;
P_0c0494ac: /* original 6046, guest PC 0x0c0494ac */
if(!s->budget--) { s->failed_pc=0x0c0494acu; return 0; }
tmp=read(ram,r[4],4);
r[4]+=4;
r[0]=tmp;
goto P_0c0494ae;
P_0c0494ae: /* original 4015, guest PC 0x0c0494ae */
if(!s->budget--) { s->failed_pc=0x0c0494aeu; return 0; }
r[17]=(r[17]&~1u)|(((int32_t)r[0]>0)!=0);
goto P_0c0494b0;
P_0c0494b0: /* original 8f03, guest PC 0x0c0494b0 */
if(!s->budget--) { s->failed_pc=0x0c0494b0u; return 0; }
cond=r[17]&1u;
r[17]=(r[17]&~1u)|(((r[0]&128u)==0)!=0);
if(!cond) { goto P_0c0494ba; }
goto P_0c0494b4;
P_0c0494b2: /* original c880, guest PC 0x0c0494b2 */
if(!s->budget--) { s->failed_pc=0x0c0494b2u; return 0; }
r[17]=(r[17]&~1u)|(((r[0]&128u)==0)!=0);
goto P_0c0494b4;
P_0c0494b4: /* original 8fd8, guest PC 0x0c0494b4 */
if(!s->budget--) { s->failed_pc=0x0c0494b4u; return 0; }
cond=r[17]&1u;
tmp=read(ram,r[4],4);
r[4]+=4;
r[3]=tmp;
if(!cond) { goto P_0c049468; }
goto P_0c0494b8;
P_0c0494b6: /* original 6346, guest PC 0x0c0494b6 */
if(!s->budget--) { s->failed_pc=0x0c0494b6u; return 0; }
tmp=read(ram,r[4],4);
r[4]+=4;
r[3]=tmp;
goto P_0c0494b8;
P_0c0494b8: /* original 74fc, guest PC 0x0c0494b8 */
if(!s->budget--) { s->failed_pc=0x0c0494b8u; return 0; }
r[4]+=0xfffffffcu;
goto P_0c0494ba;
P_0c0494ba: /* original 4f26, guest PC 0x0c0494ba */
if(!s->budget--) { s->failed_pc=0x0c0494bau; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c0494bc;
P_0c0494bc: /* original 6bf6, guest PC 0x0c0494bc */
if(!s->budget--) { s->failed_pc=0x0c0494bcu; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[11]=tmp;
goto P_0c0494be;
P_0c0494be: /* original e001, guest PC 0x0c0494be */
if(!s->budget--) { s->failed_pc=0x0c0494beu; return 0; }
r[0]=0x00000001u;
goto P_0c0494c0;
P_0c0494c0: /* original 6af6, guest PC 0x0c0494c0 */
if(!s->budget--) { s->failed_pc=0x0c0494c0u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[10]=tmp;
goto P_0c0494c2;
P_0c0494c2: /* original 74fc, guest PC 0x0c0494c2 */
if(!s->budget--) { s->failed_pc=0x0c0494c2u; return 0; }
r[4]+=0xfffffffcu;
goto P_0c0494c4;
P_0c0494c4: /* original 000b, guest PC 0x0c0494c4 */
if(!s->budget--) { s->failed_pc=0x0c0494c4u; return 0; }
target=r[16];
r[12]|=r[0];
s->pc=target; return ram->oob==0;
P_0c0494c6: /* original 2c0b, guest PC 0x0c0494c6 */
if(!s->budget--) { s->failed_pc=0x0c0494c6u; return 0; }
r[12]|=r[0];
goto P_0c0494c8;
P_0c0494c8: /* original b13a, guest PC 0x0c0494c8 */
if(!s->budget--) { s->failed_pc=0x0c0494c8u; return 0; }
target=code_base|0x0c049740u; r[16]=code_base|0x0c0494ccu;
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0494ccu) { target=s->pc; goto dispatch; }
goto P_0c0494cc;
P_0c0494ca: /* original 4310, guest PC 0x0c0494ca */
if(!s->budget--) { s->failed_pc=0x0c0494cau; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c0494cc;
P_0c0494cc: /* original b098, guest PC 0x0c0494cc */
if(!s->budget--) { s->failed_pc=0x0c0494ccu; return 0; }
target=code_base|0x0c049600u; r[16]=code_base|0x0c0494d0u;
r[4]+=0xffffff90u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0494d0u) { target=s->pc; goto dispatch; }
goto P_0c0494d0;
P_0c0494ce: /* original 7490, guest PC 0x0c0494ce */
if(!s->budget--) { s->failed_pc=0x0c0494ceu; return 0; }
r[4]+=0xffffff90u;
goto P_0c0494d0;
P_0c0494d0: /* original b136, guest PC 0x0c0494d0 */
if(!s->budget--) { s->failed_pc=0x0c0494d0u; return 0; }
target=code_base|0x0c049740u; r[16]=code_base|0x0c0494d4u;
r[11]=0x00000000u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0494d4u) { target=s->pc; goto dispatch; }
goto P_0c0494d4;
P_0c0494d2: /* original eb00, guest PC 0x0c0494d2 */
if(!s->budget--) { s->failed_pc=0x0c0494d2u; return 0; }
r[11]=0x00000000u;
goto P_0c0494d4;
P_0c0494d4: /* original eb01, guest PC 0x0c0494d4 */
if(!s->budget--) { s->failed_pc=0x0c0494d4u; return 0; }
r[11]=0x00000001u;
goto P_0c0494d6;
P_0c0494d6: /* original 0008, guest PC 0x0c0494d6 */
if(!s->budget--) { s->failed_pc=0x0c0494d6u; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c0494d8;
P_0c0494d8: /* original b162, guest PC 0x0c0494d8 */
if(!s->budget--) { s->failed_pc=0x0c0494d8u; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c0494dcu;
r[0]=0x00000000u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0494dcu) { target=s->pc; goto dispatch; }
goto P_0c0494dc;
P_0c0494da: /* original e000, guest PC 0x0c0494da */
if(!s->budget--) { s->failed_pc=0x0c0494dau; return 0; }
r[0]=0x00000000u;
goto P_0c0494dc;
P_0c0494dc: /* original a01e, guest PC 0x0c0494dc */
if(!s->budget--) { s->failed_pc=0x0c0494dcu; return 0; }
r[4]+=0x00000038u;
goto P_0c04951c;
P_0c0494de: /* original 7438, guest PC 0x0c0494de */
if(!s->budget--) { s->failed_pc=0x0c0494deu; return 0; }
r[4]+=0x00000038u;
goto P_0c0494e0;
P_0c0494e0: /* original b12e, guest PC 0x0c0494e0 */
if(!s->budget--) { s->failed_pc=0x0c0494e0u; return 0; }
target=code_base|0x0c049740u; r[16]=code_base|0x0c0494e4u;
r[11]=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0494e4u) { target=s->pc; goto dispatch; }
goto P_0c0494e4;
P_0c0494e2: /* original eb01, guest PC 0x0c0494e2 */
if(!s->budget--) { s->failed_pc=0x0c0494e2u; return 0; }
r[11]=0x00000001u;
goto P_0c0494e4;
P_0c0494e4: /* original b08c, guest PC 0x0c0494e4 */
if(!s->budget--) { s->failed_pc=0x0c0494e4u; return 0; }
target=code_base|0x0c049600u; r[16]=code_base|0x0c0494e8u;
r[4]+=0xffffff90u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0494e8u) { target=s->pc; goto dispatch; }
goto P_0c0494e8;
P_0c0494e6: /* original 7490, guest PC 0x0c0494e6 */
if(!s->budget--) { s->failed_pc=0x0c0494e6u; return 0; }
r[4]+=0xffffff90u;
goto P_0c0494e8;
P_0c0494e8: /* original b12a, guest PC 0x0c0494e8 */
if(!s->budget--) { s->failed_pc=0x0c0494e8u; return 0; }
target=code_base|0x0c049740u; r[16]=code_base|0x0c0494ecu;
r[11]=0x00000000u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0494ecu) { target=s->pc; goto dispatch; }
goto P_0c0494ec;
P_0c0494ea: /* original eb00, guest PC 0x0c0494ea */
if(!s->budget--) { s->failed_pc=0x0c0494eau; return 0; }
r[11]=0x00000000u;
goto P_0c0494ec;
P_0c0494ec: /* original eb01, guest PC 0x0c0494ec */
if(!s->budget--) { s->failed_pc=0x0c0494ecu; return 0; }
r[11]=0x00000001u;
goto P_0c0494ee;
P_0c0494ee: /* original 0008, guest PC 0x0c0494ee */
if(!s->budget--) { s->failed_pc=0x0c0494eeu; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c0494f0;
P_0c0494f0: /* original b156, guest PC 0x0c0494f0 */
if(!s->budget--) { s->failed_pc=0x0c0494f0u; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c0494f4u;
r[0]=0x00000000u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0494f4u) { target=s->pc; goto dispatch; }
goto P_0c0494f4;
P_0c0494f2: /* original e000, guest PC 0x0c0494f2 */
if(!s->budget--) { s->failed_pc=0x0c0494f2u; return 0; }
r[0]=0x00000000u;
goto P_0c0494f4;
P_0c0494f4: /* original 0008, guest PC 0x0c0494f4 */
if(!s->budget--) { s->failed_pc=0x0c0494f4u; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c0494f6;
P_0c0494f6: /* original b133, guest PC 0x0c0494f6 */
if(!s->budget--) { s->failed_pc=0x0c0494f6u; return 0; }
target=code_base|0x0c049760u; r[16]=code_base|0x0c0494fau;
r[0]=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0494fau) { target=s->pc; goto dispatch; }
goto P_0c0494fa;
P_0c0494f8: /* original e001, guest PC 0x0c0494f8 */
if(!s->budget--) { s->failed_pc=0x0c0494f8u; return 0; }
r[0]=0x00000001u;
goto P_0c0494fa;
P_0c0494fa: /* original a00f, guest PC 0x0c0494fa */
if(!s->budget--) { s->failed_pc=0x0c0494fau; return 0; }
r[4]+=0x00000038u;
goto P_0c04951c;
P_0c0494fc: /* original 7438, guest PC 0x0c0494fc */
if(!s->budget--) { s->failed_pc=0x0c0494fcu; return 0; }
r[4]+=0x00000038u;
goto P_0c0494fe;
P_0c0494fe: /* original b11f, guest PC 0x0c0494fe */
if(!s->budget--) { s->failed_pc=0x0c0494feu; return 0; }
target=code_base|0x0c049740u; r[16]=code_base|0x0c049502u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049502u) { target=s->pc; goto dispatch; }
goto P_0c049502;
P_0c049500: /* original 0009, guest PC 0x0c049500 */
if(!s->budget--) { s->failed_pc=0x0c049500u; return 0; }
goto P_0c049502;
P_0c049502: /* original 74c8, guest PC 0x0c049502 */
if(!s->budget--) { s->failed_pc=0x0c049502u; return 0; }
r[4]+=0xffffffc8u;
goto P_0c049504;
P_0c049504: /* original b07c, guest PC 0x0c049504 */
if(!s->budget--) { s->failed_pc=0x0c049504u; return 0; }
target=code_base|0x0c049600u; r[16]=code_base|0x0c049508u;
r[4]+=0xffffff90u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049508u) { target=s->pc; goto dispatch; }
goto P_0c049508;
P_0c049506: /* original 7490, guest PC 0x0c049506 */
if(!s->budget--) { s->failed_pc=0x0c049506u; return 0; }
r[4]+=0xffffff90u;
goto P_0c049508;
P_0c049508: /* original b11a, guest PC 0x0c049508 */
if(!s->budget--) { s->failed_pc=0x0c049508u; return 0; }
target=code_base|0x0c049740u; r[16]=code_base|0x0c04950cu;
r[11]+=0xfffffffeu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c04950cu) { target=s->pc; goto dispatch; }
goto P_0c04950c;
P_0c04950a: /* original 7bfe, guest PC 0x0c04950a */
if(!s->budget--) { s->failed_pc=0x0c04950au; return 0; }
r[11]+=0xfffffffeu;
goto P_0c04950c;
P_0c04950c: /* original b078, guest PC 0x0c04950c */
if(!s->budget--) { s->failed_pc=0x0c04950cu; return 0; }
target=code_base|0x0c049600u; r[16]=code_base|0x0c049510u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049510u) { target=s->pc; goto dispatch; }
goto P_0c049510;
P_0c04950e: /* original 0009, guest PC 0x0c04950e */
if(!s->budget--) { s->failed_pc=0x0c04950eu; return 0; }
goto P_0c049510;
P_0c049510: /* original b116, guest PC 0x0c049510 */
if(!s->budget--) { s->failed_pc=0x0c049510u; return 0; }
target=code_base|0x0c049740u; r[16]=code_base|0x0c049514u;
r[11]+=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049514u) { target=s->pc; goto dispatch; }
goto P_0c049514;
P_0c049512: /* original 7b01, guest PC 0x0c049512 */
if(!s->budget--) { s->failed_pc=0x0c049512u; return 0; }
r[11]+=0x00000001u;
goto P_0c049514;
P_0c049514: /* original 7438, guest PC 0x0c049514 */
if(!s->budget--) { s->failed_pc=0x0c049514u; return 0; }
r[4]+=0x00000038u;
goto P_0c049516;
P_0c049516: /* original 7b01, guest PC 0x0c049516 */
if(!s->budget--) { s->failed_pc=0x0c049516u; return 0; }
r[11]+=0x00000001u;
goto P_0c049518;
P_0c049518: /* original a005, guest PC 0x0c049518 */
if(!s->budget--) { s->failed_pc=0x0c049518u; return 0; }
r[0]=r[9];
goto P_0c049526;
P_0c04951a: /* original 6093, guest PC 0x0c04951a */
if(!s->budget--) { s->failed_pc=0x0c04951au; return 0; }
r[0]=r[9];
goto P_0c04951c;
P_0c04951c: /* original b070, guest PC 0x0c04951c */
if(!s->budget--) { s->failed_pc=0x0c04951cu; return 0; }
target=code_base|0x0c049600u; r[16]=code_base|0x0c049520u;
r[11]+=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049520u) { target=s->pc; goto dispatch; }
goto P_0c049520;
P_0c04951e: /* original 7b01, guest PC 0x0c04951e */
if(!s->budget--) { s->failed_pc=0x0c04951eu; return 0; }
r[11]+=0x00000001u;
goto P_0c049520;
P_0c049520: /* original b10e, guest PC 0x0c049520 */
if(!s->budget--) { s->failed_pc=0x0c049520u; return 0; }
target=code_base|0x0c049740u; r[16]=code_base|0x0c049524u;
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049524u) { target=s->pc; goto dispatch; }
goto P_0c049524;
P_0c049522: /* original 4924, guest PC 0x0c049522 */
if(!s->budget--) { s->failed_pc=0x0c049522u; return 0; }
tmp=r[9]>>31; r[9]=(r[9]<<1)|(r[17]&1u);
r[17]=(r[17]&~1u)|((tmp)!=0);
goto P_0c049524;
P_0c049524: /* original 6093, guest PC 0x0c049524 */
if(!s->budget--) { s->failed_pc=0x0c049524u; return 0; }
r[0]=r[9];
goto P_0c049526;
P_0c049526: /* original c907, guest PC 0x0c049526 */
if(!s->budget--) { s->failed_pc=0x0c049526u; return 0; }
r[0]&=7u;
goto P_0c049528;
P_0c049528: /* original 4008, guest PC 0x0c049528 */
if(!s->budget--) { s->failed_pc=0x0c049528u; return 0; }
r[0]<<=2;
goto P_0c04952a;
P_0c04952a: /* original 0023, guest PC 0x0c04952a */
if(!s->budget--) { s->failed_pc=0x0c04952au; return 0; }
target=r[0]+0x0c04952eu;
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
P_0c04952c: /* original 0009, guest PC 0x0c04952c */
if(!s->budget--) { s->failed_pc=0x0c04952cu; return 0; }
goto P_0c04952e;
P_0c04952e: /* original 0009, guest PC 0x0c04952e */
if(!s->budget--) { s->failed_pc=0x0c04952eu; return 0; }
goto P_0c049530;
P_0c049530: /* original 0009, guest PC 0x0c049530 */
if(!s->budget--) { s->failed_pc=0x0c049530u; return 0; }
goto P_0c049532;
P_0c049532: /* original a00c, guest PC 0x0c049532 */
if(!s->budget--) { s->failed_pc=0x0c049532u; return 0; }
goto P_0c04954e;
P_0c049534: /* original 0009, guest PC 0x0c049534 */
if(!s->budget--) { s->failed_pc=0x0c049534u; return 0; }
goto P_0c049536;
P_0c049536: /* original a019, guest PC 0x0c049536 */
if(!s->budget--) { s->failed_pc=0x0c049536u; return 0; }
goto P_0c04956c;
P_0c049538: /* original 0009, guest PC 0x0c049538 */
if(!s->budget--) { s->failed_pc=0x0c049538u; return 0; }
goto P_0c04953a;
P_0c04953a: /* original a024, guest PC 0x0c04953a */
if(!s->budget--) { s->failed_pc=0x0c04953au; return 0; }
goto P_0c049586;
P_0c04953c: /* original 0009, guest PC 0x0c04953c */
if(!s->budget--) { s->failed_pc=0x0c04953cu; return 0; }
goto P_0c04953e;
P_0c04953e: /* original a02a, guest PC 0x0c04953e */
if(!s->budget--) { s->failed_pc=0x0c04953eu; return 0; }
goto P_0c049596;
P_0c049540: /* original 0009, guest PC 0x0c049540 */
if(!s->budget--) { s->failed_pc=0x0c049540u; return 0; }
goto P_0c049542;
P_0c049542: /* original a038, guest PC 0x0c049542 */
if(!s->budget--) { s->failed_pc=0x0c049542u; return 0; }
goto P_0c0495b6;
P_0c049544: /* original 0009, guest PC 0x0c049544 */
if(!s->budget--) { s->failed_pc=0x0c049544u; return 0; }
goto P_0c049546;
P_0c049546: /* original a03d, guest PC 0x0c049546 */
if(!s->budget--) { s->failed_pc=0x0c049546u; return 0; }
goto P_0c0495c4;
P_0c049548: /* original 0009, guest PC 0x0c049548 */
if(!s->budget--) { s->failed_pc=0x0c049548u; return 0; }
goto P_0c04954a;
P_0c04954a: /* original 0009, guest PC 0x0c04954a */
if(!s->budget--) { s->failed_pc=0x0c04954au; return 0; }
goto P_0c04954c;
P_0c04954c: /* original 0009, guest PC 0x0c04954c */
if(!s->budget--) { s->failed_pc=0x0c04954cu; return 0; }
goto P_0c04954e;
P_0c04954e: /* original 60b3, guest PC 0x0c04954e */
if(!s->budget--) { s->failed_pc=0x0c04954eu; return 0; }
r[0]=r[11];
goto P_0c049550;
P_0c049550: /* original 0008, guest PC 0x0c049550 */
if(!s->budget--) { s->failed_pc=0x0c049550u; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c049552;
P_0c049552: /* original b125, guest PC 0x0c049552 */
if(!s->budget--) { s->failed_pc=0x0c049552u; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c049556u;
r[0]+=0xfffffffeu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049556u) { target=s->pc; goto dispatch; }
goto P_0c049556;
P_0c049554: /* original 70fe, guest PC 0x0c049554 */
if(!s->budget--) { s->failed_pc=0x0c049554u; return 0; }
r[0]+=0xfffffffeu;
goto P_0c049556;
P_0c049556: /* original 60b3, guest PC 0x0c049556 */
if(!s->budget--) { s->failed_pc=0x0c049556u; return 0; }
r[0]=r[11];
goto P_0c049558;
P_0c049558: /* original 0008, guest PC 0x0c049558 */
if(!s->budget--) { s->failed_pc=0x0c049558u; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c04955a;
P_0c04955a: /* original b101, guest PC 0x0c04955a */
if(!s->budget--) { s->failed_pc=0x0c04955au; return 0; }
target=code_base|0x0c049760u; r[16]=code_base|0x0c04955eu;
r[0]+=0xffffffffu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c04955eu) { target=s->pc; goto dispatch; }
goto P_0c04955e;
P_0c04955c: /* original 70ff, guest PC 0x0c04955c */
if(!s->budget--) { s->failed_pc=0x0c04955cu; return 0; }
r[0]+=0xffffffffu;
goto P_0c04955e;
P_0c04955e: /* original 60b3, guest PC 0x0c04955e */
if(!s->budget--) { s->failed_pc=0x0c04955eu; return 0; }
r[0]=r[11];
goto P_0c049560;
P_0c049560: /* original 4310, guest PC 0x0c049560 */
if(!s->budget--) { s->failed_pc=0x0c049560u; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c049562;
P_0c049562: /* original b11d, guest PC 0x0c049562 */
if(!s->budget--) { s->failed_pc=0x0c049562u; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c049566u;
r[0]+=0xffffffffu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049566u) { target=s->pc; goto dispatch; }
goto P_0c049566;
P_0c049564: /* original 70ff, guest PC 0x0c049564 */
if(!s->budget--) { s->failed_pc=0x0c049564u; return 0; }
r[0]+=0xffffffffu;
goto P_0c049566;
P_0c049566: /* original 8bd9, guest PC 0x0c049566 */
if(!s->budget--) { s->failed_pc=0x0c049566u; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c04951c; }
goto P_0c049568;
P_0c049568: /* original afa0, guest PC 0x0c049568 */
if(!s->budget--) { s->failed_pc=0x0c049568u; return 0; }
goto P_0c0494ac;
P_0c04956a: /* original 0009, guest PC 0x0c04956a */
if(!s->budget--) { s->failed_pc=0x0c04956au; return 0; }
goto P_0c04956c;
P_0c04956c: /* original 0008, guest PC 0x0c04956c */
if(!s->budget--) { s->failed_pc=0x0c04956cu; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c04956e;
P_0c04956e: /* original b0f7, guest PC 0x0c04956e */
if(!s->budget--) { s->failed_pc=0x0c04956eu; return 0; }
target=code_base|0x0c049760u; r[16]=code_base|0x0c049572u;
r[0]=r[11];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049572u) { target=s->pc; goto dispatch; }
goto P_0c049572;
P_0c049570: /* original 60b3, guest PC 0x0c049570 */
if(!s->budget--) { s->failed_pc=0x0c049570u; return 0; }
r[0]=r[11];
goto P_0c049572;
P_0c049572: /* original 60b3, guest PC 0x0c049572 */
if(!s->budget--) { s->failed_pc=0x0c049572u; return 0; }
r[0]=r[11];
goto P_0c049574;
P_0c049574: /* original 0008, guest PC 0x0c049574 */
if(!s->budget--) { s->failed_pc=0x0c049574u; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c049576;
P_0c049576: /* original b113, guest PC 0x0c049576 */
if(!s->budget--) { s->failed_pc=0x0c049576u; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c04957au;
r[0]+=0xffffffffu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c04957au) { target=s->pc; goto dispatch; }
goto P_0c04957a;
P_0c049578: /* original 70ff, guest PC 0x0c049578 */
if(!s->budget--) { s->failed_pc=0x0c049578u; return 0; }
r[0]+=0xffffffffu;
goto P_0c04957a;
P_0c04957a: /* original 4310, guest PC 0x0c04957a */
if(!s->budget--) { s->failed_pc=0x0c04957au; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c04957c;
P_0c04957c: /* original b0f0, guest PC 0x0c04957c */
if(!s->budget--) { s->failed_pc=0x0c04957cu; return 0; }
target=code_base|0x0c049760u; r[16]=code_base|0x0c049580u;
r[0]=r[11];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c049580u) { target=s->pc; goto dispatch; }
goto P_0c049580;
P_0c04957e: /* original 60b3, guest PC 0x0c04957e */
if(!s->budget--) { s->failed_pc=0x0c04957eu; return 0; }
r[0]=r[11];
goto P_0c049580;
P_0c049580: /* original 8bcc, guest PC 0x0c049580 */
if(!s->budget--) { s->failed_pc=0x0c049580u; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c04951c; }
goto P_0c049582;
P_0c049582: /* original af93, guest PC 0x0c049582 */
if(!s->budget--) { s->failed_pc=0x0c049582u; return 0; }
goto P_0c0494ac;
P_0c049584: /* original 0009, guest PC 0x0c049584 */
if(!s->budget--) { s->failed_pc=0x0c049584u; return 0; }
goto P_0c049586;
P_0c049586: /* original 60b3, guest PC 0x0c049586 */
if(!s->budget--) { s->failed_pc=0x0c049586u; return 0; }
r[0]=r[11];
goto P_0c049588;
P_0c049588: /* original 0018, guest PC 0x0c049588 */
if(!s->budget--) { s->failed_pc=0x0c049588u; return 0; }
r[17]=(r[17]&~1u)|((1)!=0);
goto P_0c04958a;
P_0c04958a: /* original b109, guest PC 0x0c04958a */
if(!s->budget--) { s->failed_pc=0x0c04958au; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c04958eu;
r[0]+=0xfffffffeu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c04958eu) { target=s->pc; goto dispatch; }
goto P_0c04958e;
P_0c04958c: /* original 70fe, guest PC 0x0c04958c */
if(!s->budget--) { s->failed_pc=0x0c04958cu; return 0; }
r[0]+=0xfffffffeu;
goto P_0c04958e;
P_0c04958e: /* original 4310, guest PC 0x0c04958e */
if(!s->budget--) { s->failed_pc=0x0c04958eu; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c049590;
P_0c049590: /* original 890f, guest PC 0x0c049590 */
if(!s->budget--) { s->failed_pc=0x0c049590u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0495b2; }
goto P_0c049592;
P_0c049592: /* original af85, guest PC 0x0c049592 */
if(!s->budget--) { s->failed_pc=0x0c049592u; return 0; }
goto P_0c0494a0;
P_0c049594: /* original 0009, guest PC 0x0c049594 */
if(!s->budget--) { s->failed_pc=0x0c049594u; return 0; }
goto P_0c049596;
P_0c049596: /* original 60b3, guest PC 0x0c049596 */
if(!s->budget--) { s->failed_pc=0x0c049596u; return 0; }
r[0]=r[11];
goto P_0c049598;
P_0c049598: /* original 0008, guest PC 0x0c049598 */
if(!s->budget--) { s->failed_pc=0x0c049598u; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c04959a;
P_0c04959a: /* original b101, guest PC 0x0c04959a */
if(!s->budget--) { s->failed_pc=0x0c04959au; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c04959eu;
r[0]+=0xfffffffeu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c04959eu) { target=s->pc; goto dispatch; }
goto P_0c04959e;
P_0c04959c: /* original 70fe, guest PC 0x0c04959c */
if(!s->budget--) { s->failed_pc=0x0c04959cu; return 0; }
r[0]+=0xfffffffeu;
goto P_0c04959e;
P_0c04959e: /* original 60b3, guest PC 0x0c04959e */
if(!s->budget--) { s->failed_pc=0x0c04959eu; return 0; }
r[0]=r[11];
goto P_0c0495a0;
P_0c0495a0: /* original 0008, guest PC 0x0c0495a0 */
if(!s->budget--) { s->failed_pc=0x0c0495a0u; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c0495a2;
P_0c0495a2: /* original b0dd, guest PC 0x0c0495a2 */
if(!s->budget--) { s->failed_pc=0x0c0495a2u; return 0; }
target=code_base|0x0c049760u; r[16]=code_base|0x0c0495a6u;
r[0]+=0xffffffffu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0495a6u) { target=s->pc; goto dispatch; }
goto P_0c0495a6;
P_0c0495a4: /* original 70ff, guest PC 0x0c0495a4 */
if(!s->budget--) { s->failed_pc=0x0c0495a4u; return 0; }
r[0]+=0xffffffffu;
goto P_0c0495a6;
P_0c0495a6: /* original 4310, guest PC 0x0c0495a6 */
if(!s->budget--) { s->failed_pc=0x0c0495a6u; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c0495a8;
P_0c0495a8: /* original b0da, guest PC 0x0c0495a8 */
if(!s->budget--) { s->failed_pc=0x0c0495a8u; return 0; }
target=code_base|0x0c049760u; r[16]=code_base|0x0c0495acu;
r[0]=r[11];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0495acu) { target=s->pc; goto dispatch; }
goto P_0c0495ac;
P_0c0495aa: /* original 60b3, guest PC 0x0c0495aa */
if(!s->budget--) { s->failed_pc=0x0c0495aau; return 0; }
r[0]=r[11];
goto P_0c0495ac;
P_0c0495ac: /* original 8901, guest PC 0x0c0495ac */
if(!s->budget--) { s->failed_pc=0x0c0495acu; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0495b2; }
goto P_0c0495ae;
P_0c0495ae: /* original af68, guest PC 0x0c0495ae */
if(!s->budget--) { s->failed_pc=0x0c0495aeu; return 0; }
r[11]+=0x00000001u;
goto P_0c049482;
P_0c0495b0: /* original 7b01, guest PC 0x0c0495b0 */
if(!s->budget--) { s->failed_pc=0x0c0495b0u; return 0; }
r[11]+=0x00000001u;
goto P_0c0495b2;
P_0c0495b2: /* original af7b, guest PC 0x0c0495b2 */
if(!s->budget--) { s->failed_pc=0x0c0495b2u; return 0; }
goto P_0c0494ac;
P_0c0495b4: /* original 0009, guest PC 0x0c0495b4 */
if(!s->budget--) { s->failed_pc=0x0c0495b4u; return 0; }
goto P_0c0495b6;
P_0c0495b6: /* original 60b3, guest PC 0x0c0495b6 */
if(!s->budget--) { s->failed_pc=0x0c0495b6u; return 0; }
r[0]=r[11];
goto P_0c0495b8;
P_0c0495b8: /* original 4310, guest PC 0x0c0495b8 */
if(!s->budget--) { s->failed_pc=0x0c0495b8u; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c0495ba;
P_0c0495ba: /* original b0f1, guest PC 0x0c0495ba */
if(!s->budget--) { s->failed_pc=0x0c0495bau; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c0495beu;
r[0]+=0xffffffffu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0495beu) { target=s->pc; goto dispatch; }
goto P_0c0495be;
P_0c0495bc: /* original 70ff, guest PC 0x0c0495bc */
if(!s->budget--) { s->failed_pc=0x0c0495bcu; return 0; }
r[0]+=0xffffffffu;
goto P_0c0495be;
P_0c0495be: /* original 8bad, guest PC 0x0c0495be */
if(!s->budget--) { s->failed_pc=0x0c0495beu; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c04951c; }
goto P_0c0495c0;
P_0c0495c0: /* original af74, guest PC 0x0c0495c0 */
if(!s->budget--) { s->failed_pc=0x0c0495c0u; return 0; }
goto P_0c0494ac;
P_0c0495c2: /* original 0009, guest PC 0x0c0495c2 */
if(!s->budget--) { s->failed_pc=0x0c0495c2u; return 0; }
goto P_0c0495c4;
P_0c0495c4: /* original 60b3, guest PC 0x0c0495c4 */
if(!s->budget--) { s->failed_pc=0x0c0495c4u; return 0; }
r[0]=r[11];
goto P_0c0495c6;
P_0c0495c6: /* original c801, guest PC 0x0c0495c6 */
if(!s->budget--) { s->failed_pc=0x0c0495c6u; return 0; }
r[17]=(r[17]&~1u)|(((r[0]&1u)==0)!=0);
goto P_0c0495c8;
P_0c0495c8: /* original 8903, guest PC 0x0c0495c8 */
if(!s->budget--) { s->failed_pc=0x0c0495c8u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0495d2; }
goto P_0c0495ca;
P_0c0495ca: /* original 60b3, guest PC 0x0c0495ca */
if(!s->budget--) { s->failed_pc=0x0c0495cau; return 0; }
r[0]=r[11];
goto P_0c0495cc;
P_0c0495cc: /* original 0008, guest PC 0x0c0495cc */
if(!s->budget--) { s->failed_pc=0x0c0495ccu; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c0495ce;
P_0c0495ce: /* original b0e7, guest PC 0x0c0495ce */
if(!s->budget--) { s->failed_pc=0x0c0495ceu; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c0495d2u;
r[0]+=0xffffffffu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0495d2u) { target=s->pc; goto dispatch; }
goto P_0c0495d2;
P_0c0495d0: /* original 70ff, guest PC 0x0c0495d0 */
if(!s->budget--) { s->failed_pc=0x0c0495d0u; return 0; }
r[0]+=0xffffffffu;
goto P_0c0495d2;
P_0c0495d2: /* original 60b3, guest PC 0x0c0495d2 */
if(!s->budget--) { s->failed_pc=0x0c0495d2u; return 0; }
r[0]=r[11];
goto P_0c0495d4;
P_0c0495d4: /* original 0008, guest PC 0x0c0495d4 */
if(!s->budget--) { s->failed_pc=0x0c0495d4u; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c0495d6;
P_0c0495d6: /* original b0e3, guest PC 0x0c0495d6 */
if(!s->budget--) { s->failed_pc=0x0c0495d6u; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c0495dau;
r[0]+=0xfffffffeu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0495dau) { target=s->pc; goto dispatch; }
goto P_0c0495da;
P_0c0495d8: /* original 70fe, guest PC 0x0c0495d8 */
if(!s->budget--) { s->failed_pc=0x0c0495d8u; return 0; }
r[0]+=0xfffffffeu;
goto P_0c0495da;
P_0c0495da: /* original 60b3, guest PC 0x0c0495da */
if(!s->budget--) { s->failed_pc=0x0c0495dau; return 0; }
r[0]=r[11];
goto P_0c0495dc;
P_0c0495dc: /* original 0008, guest PC 0x0c0495dc */
if(!s->budget--) { s->failed_pc=0x0c0495dcu; return 0; }
r[17]=(r[17]&~1u)|((0)!=0);
goto P_0c0495de;
P_0c0495de: /* original b0df, guest PC 0x0c0495de */
if(!s->budget--) { s->failed_pc=0x0c0495deu; return 0; }
target=code_base|0x0c0497a0u; r[16]=code_base|0x0c0495e2u;
r[0]+=0xffffffffu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0495e2u) { target=s->pc; goto dispatch; }
goto P_0c0495e2;
P_0c0495e0: /* original 70ff, guest PC 0x0c0495e0 */
if(!s->budget--) { s->failed_pc=0x0c0495e0u; return 0; }
r[0]+=0xffffffffu;
goto P_0c0495e2;
P_0c0495e2: /* original 4310, guest PC 0x0c0495e2 */
if(!s->budget--) { s->failed_pc=0x0c0495e2u; return 0; }
--r[3];
r[17]=(r[17]&~1u)|((r[3]==0)!=0);
goto P_0c0495e4;
P_0c0495e4: /* original b0bc, guest PC 0x0c0495e4 */
if(!s->budget--) { s->failed_pc=0x0c0495e4u; return 0; }
target=code_base|0x0c049760u; r[16]=code_base|0x0c0495e8u;
r[0]=r[11];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0495e8u) { target=s->pc; goto dispatch; }
goto P_0c0495e8;
P_0c0495e6: /* original 60b3, guest PC 0x0c0495e6 */
if(!s->budget--) { s->failed_pc=0x0c0495e6u; return 0; }
r[0]=r[11];
goto P_0c0495e8;
P_0c0495e8: /* original 8b98, guest PC 0x0c0495e8 */
if(!s->budget--) { s->failed_pc=0x0c0495e8u; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c04951c; }
goto P_0c0495ea;
P_0c0495ea: /* original af5f, guest PC 0x0c0495ea */
if(!s->budget--) { s->failed_pc=0x0c0495eau; return 0; }
goto P_0c0494ac;
P_0c0495ec: /* original 0009, guest PC 0x0c0495ec */
if(!s->budget--) { s->failed_pc=0x0c0495ecu; return 0; }
if(!vf3_matrix_family(0x0c0495eeu,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c0495eeu; return 0; } return 1;
unsupported: s->failed_pc=target; return 0;
}
static const uint32_t owned_pcs[]={
0x0c049468u,0x0c04946au,0x0c04946cu,0x0c04946eu,0x0c049470u,0x0c049472u,0x0c049474u,0x0c049476u,0x0c049478u,0x0c04947au,0x0c04947cu,0x0c04947eu,0x0c049480u,0x0c049482u,0x0c049484u,0x0c049486u,
0x0c049488u,0x0c04948au,0x0c04948cu,0x0c04948eu,0x0c049490u,0x0c049492u,0x0c049494u,0x0c049496u,0x0c049498u,0x0c04949au,0x0c04949cu,0x0c04949eu,0x0c0494a0u,0x0c0494a2u,0x0c0494a4u,0x0c0494a6u,
0x0c0494a8u,0x0c0494aau,0x0c0494acu,0x0c0494aeu,0x0c0494b0u,0x0c0494b2u,0x0c0494b4u,0x0c0494b6u,0x0c0494b8u,0x0c0494bau,0x0c0494bcu,0x0c0494beu,0x0c0494c0u,0x0c0494c2u,0x0c0494c4u,0x0c0494c6u,
0x0c0494c8u,0x0c0494cau,0x0c0494ccu,0x0c0494ceu,0x0c0494d0u,0x0c0494d2u,0x0c0494d4u,0x0c0494d6u,0x0c0494d8u,0x0c0494dau,0x0c0494dcu,0x0c0494deu,0x0c0494e0u,0x0c0494e2u,0x0c0494e4u,0x0c0494e6u,
0x0c0494e8u,0x0c0494eau,0x0c0494ecu,0x0c0494eeu,0x0c0494f0u,0x0c0494f2u,0x0c0494f4u,0x0c0494f6u,0x0c0494f8u,0x0c0494fau,0x0c0494fcu,0x0c0494feu,0x0c049500u,0x0c049502u,0x0c049504u,0x0c049506u,
0x0c049508u,0x0c04950au,0x0c04950cu,0x0c04950eu,0x0c049510u,0x0c049512u,0x0c049514u,0x0c049516u,0x0c049518u,0x0c04951au,0x0c04951cu,0x0c04951eu,0x0c049520u,0x0c049522u,0x0c049524u,0x0c049526u,
0x0c049528u,0x0c04952au,0x0c04952cu,0x0c04952eu,0x0c049530u,0x0c049532u,0x0c049534u,0x0c049536u,0x0c049538u,0x0c04953au,0x0c04953cu,0x0c04953eu,0x0c049540u,0x0c049542u,0x0c049544u,0x0c049546u,
0x0c049548u,0x0c04954au,0x0c04954cu,0x0c04954eu,0x0c049550u,0x0c049552u,0x0c049554u,0x0c049556u,0x0c049558u,0x0c04955au,0x0c04955cu,0x0c04955eu,0x0c049560u,0x0c049562u,0x0c049564u,0x0c049566u,
0x0c049568u,0x0c04956au,0x0c04956cu,0x0c04956eu,0x0c049570u,0x0c049572u,0x0c049574u,0x0c049576u,0x0c049578u,0x0c04957au,0x0c04957cu,0x0c04957eu,0x0c049580u,0x0c049582u,0x0c049584u,0x0c049586u,
0x0c049588u,0x0c04958au,0x0c04958cu,0x0c04958eu,0x0c049590u,0x0c049592u,0x0c049594u,0x0c049596u,0x0c049598u,0x0c04959au,0x0c04959cu,0x0c04959eu,0x0c0495a0u,0x0c0495a2u,0x0c0495a4u,0x0c0495a6u,
0x0c0495a8u,0x0c0495aau,0x0c0495acu,0x0c0495aeu,0x0c0495b0u,0x0c0495b2u,0x0c0495b4u,0x0c0495b6u,0x0c0495b8u,0x0c0495bau,0x0c0495bcu,0x0c0495beu,0x0c0495c0u,0x0c0495c2u,0x0c0495c4u,0x0c0495c6u,
0x0c0495c8u,0x0c0495cau,0x0c0495ccu,0x0c0495ceu,0x0c0495d0u,0x0c0495d2u,0x0c0495d4u,0x0c0495d6u,0x0c0495d8u,0x0c0495dau,0x0c0495dcu,0x0c0495deu,0x0c0495e0u,0x0c0495e2u,0x0c0495e4u,0x0c0495e6u,
0x0c0495e8u,0x0c0495eau,0x0c0495ecu,
};
static const uint32_t claim_pcs[]={
0x0c04952eu,0x0c049530u,0x0c049532u,0x0c049534u,0x0c049536u,0x0c049538u,0x0c04953au,0x0c04953cu,0x0c04953eu,0x0c049540u,0x0c049542u,0x0c049544u,0x0c049546u,0x0c049548u,0x0c04954au,0x0c04954cu,
0x0c04954eu,0x0c049550u,0x0c049552u,0x0c049554u,0x0c049556u,0x0c049558u,0x0c04955au,0x0c04955cu,0x0c04955eu,0x0c049560u,0x0c049562u,0x0c049564u,0x0c049566u,0x0c049568u,0x0c04956au,0x0c04956cu,
0x0c04956eu,0x0c049570u,0x0c049572u,0x0c049574u,0x0c049576u,0x0c049578u,0x0c04957au,0x0c04957cu,0x0c04957eu,0x0c049580u,0x0c049582u,0x0c049584u,0x0c049586u,0x0c049588u,0x0c04958au,0x0c04958cu,
0x0c04958eu,0x0c049590u,0x0c049592u,0x0c049594u,0x0c049596u,0x0c049598u,0x0c04959au,0x0c04959cu,0x0c04959eu,0x0c0495a0u,0x0c0495a2u,0x0c0495a4u,0x0c0495a6u,0x0c0495a8u,0x0c0495aau,0x0c0495acu,
0x0c0495aeu,0x0c0495b0u,0x0c0495b2u,0x0c0495b4u,0x0c0495b6u,0x0c0495b8u,0x0c0495bau,0x0c0495bcu,0x0c0495beu,0x0c0495c0u,0x0c0495c2u,0x0c0495c4u,0x0c0495c6u,0x0c0495c8u,0x0c0495cau,0x0c0495ccu,
0x0c0495ceu,0x0c0495d0u,0x0c0495d2u,0x0c0495d4u,0x0c0495d6u,0x0c0495d8u,0x0c0495dau,0x0c0495dcu,0x0c0495deu,0x0c0495e0u,0x0c0495e2u,0x0c0495e4u,0x0c0495e6u,0x0c0495e8u,0x0c0495eau,0x0c0495ecu,
};
int vf3_display_clip_recovery_contains(uint32_t pc) {
pc&=0x1fffffffu; unsigned lo=0,hi=sizeof(claim_pcs)/sizeof(claim_pcs[0]);
while(lo<hi) { unsigned mid=lo+(hi-lo)/2; if(claim_pcs[mid]<pc) lo=mid+1; else hi=mid; }
return lo<sizeof(claim_pcs)/sizeof(claim_pcs[0]) && claim_pcs[lo]==pc;
}
