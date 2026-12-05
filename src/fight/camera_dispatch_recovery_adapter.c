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
int vf3_camera_dispatch_recovery(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
uint32_t *r=s->v,*fr=r+21,*xf=r+37,target=entry,cond=0,tmp=0; uint64_t wide=0;
/* The code base is the mirror the code runs under: 0x0c, 0x8c or 0xac.  A call hands the callee the mirror it jumped to (the router masks the entry PC to 29 bits, which loses it); a direct entry falls back to the alias the caller left in the link register. */
uint32_t code_base=(vf3_matrix_call_alias_pc==(entry&0x1fffffffu))?vf3_matrix_call_alias:(((entry&0xff000000u)==0x8c000000u)?(((r[16]&0xff000000u)==0x0c000000u)?0x0c000000u:0x8c000000u):(entry&0xff000000u));
dispatch:
if(!s->budget--) goto unsupported;
switch(target&0x1fffffffu) {
case 0x0c06d70au: goto P_0c06d70a;
case 0x0c06d70cu: goto P_0c06d70c;
case 0x0c06d70eu: goto P_0c06d70e;
case 0x0c06d710u: goto P_0c06d710;
case 0x0c06d716u: goto P_0c06d716;
case 0x0c06d718u: goto P_0c06d718;
case 0x0c06d73cu: goto P_0c06d73c;
case 0x0c06d73eu: goto P_0c06d73e;
case 0x0c06d740u: goto P_0c06d740;
case 0x0c06d742u: goto P_0c06d742;
case 0x0c06d744u: goto P_0c06d744;
case 0x0c06d746u: goto P_0c06d746;
case 0x0c06d748u: goto P_0c06d748;
case 0x0c06d74au: goto P_0c06d74a;
case 0x0c06d74cu: goto P_0c06d74c;
case 0x0c06d74eu: goto P_0c06d74e;
case 0x0c06d750u: goto P_0c06d750;
case 0x0c06d752u: goto P_0c06d752;
case 0x0c06d754u: goto P_0c06d754;
case 0x0c06d756u: goto P_0c06d756;
case 0x0c06d758u: goto P_0c06d758;
case 0x0c06d75au: goto P_0c06d75a;
case 0x0c06d75cu: goto P_0c06d75c;
case 0x0c06d75eu: goto P_0c06d75e;
case 0x0c06d760u: goto P_0c06d760;
case 0x0c06d762u: goto P_0c06d762;
case 0x0c06d764u: goto P_0c06d764;
case 0x0c06d766u: goto P_0c06d766;
case 0x0c06d768u: goto P_0c06d768;
case 0x0c06d76au: goto P_0c06d76a;
case 0x0c06d76cu: goto P_0c06d76c;
case 0x0c06d76eu: goto P_0c06d76e;
case 0x0c08f548u: goto P_0c08f548;
case 0x0c08f54au: goto P_0c08f54a;
case 0x0c08f54cu: goto P_0c08f54c;
case 0x0c08f54eu: goto P_0c08f54e;
case 0x0c08f550u: goto P_0c08f550;
case 0x0c08f552u: goto P_0c08f552;
case 0x0c08f554u: goto P_0c08f554;
case 0x0c08f556u: goto P_0c08f556;
case 0x0c08f558u: goto P_0c08f558;
case 0x0c08f55au: goto P_0c08f55a;
case 0x0c08f55cu: goto P_0c08f55c;
case 0x0c08f55eu: goto P_0c08f55e;
case 0x0c08f560u: goto P_0c08f560;
case 0x0c08f562u: goto P_0c08f562;
case 0x0c08f564u: goto P_0c08f564;
case 0x0c08f566u: goto P_0c08f566;
case 0x0c08f568u: goto P_0c08f568;
case 0x0c08f56au: goto P_0c08f56a;
case 0x0c08f56cu: goto P_0c08f56c;
case 0x0c08f56eu: goto P_0c08f56e;
case 0x0c08f570u: goto P_0c08f570;
case 0x0c08f572u: goto P_0c08f572;
case 0x0c08f574u: goto P_0c08f574;
case 0x0c08f576u: goto P_0c08f576;
case 0x0c08f578u: goto P_0c08f578;
case 0x0c08f57au: goto P_0c08f57a;
case 0x0c08f57cu: goto P_0c08f57c;
case 0x0c08f57eu: goto P_0c08f57e;
case 0x0c08f580u: goto P_0c08f580;
case 0x0c08f5beu: goto P_0c08f5be;
case 0x0c08f5c0u: goto P_0c08f5c0;
case 0x0c090e10u: goto P_0c090e10;
case 0x0c090e12u: goto P_0c090e12;
case 0x0c090e14u: goto P_0c090e14;
case 0x0c090e16u: goto P_0c090e16;
case 0x0c090e18u: goto P_0c090e18;
case 0x0c090e1au: goto P_0c090e1a;
case 0x0c090e1cu: goto P_0c090e1c;
case 0x0c090e1eu: goto P_0c090e1e;
case 0x0c090e20u: goto P_0c090e20;
case 0x0c090e22u: goto P_0c090e22;
case 0x0c090e24u: goto P_0c090e24;
case 0x0c090e26u: goto P_0c090e26;
case 0x0c090e28u: goto P_0c090e28;
case 0x0c090e2au: goto P_0c090e2a;
case 0x0c090e2cu: goto P_0c090e2c;
case 0x0c090e2eu: goto P_0c090e2e;
case 0x0c090e30u: goto P_0c090e30;
case 0x0c090e32u: goto P_0c090e32;
case 0x0c090e34u: goto P_0c090e34;
case 0x0c090e36u: goto P_0c090e36;
case 0x0c090e38u: goto P_0c090e38;
case 0x0c090e3au: goto P_0c090e3a;
case 0x0c090e3cu: goto P_0c090e3c;
case 0x0c090e3eu: goto P_0c090e3e;
case 0x0c090e40u: goto P_0c090e40;
case 0x0c090e42u: goto P_0c090e42;
case 0x0c090e44u: goto P_0c090e44;
case 0x0c090e46u: goto P_0c090e46;
case 0x0c090e48u: goto P_0c090e48;
case 0x0c090e4au: goto P_0c090e4a;
case 0x0c090e4cu: goto P_0c090e4c;
case 0x0c090e4eu: goto P_0c090e4e;
case 0x0c090e50u: goto P_0c090e50;
case 0x0c090e52u: goto P_0c090e52;
case 0x0c090e54u: goto P_0c090e54;
case 0x0c090e56u: goto P_0c090e56;
case 0x0c090e58u: goto P_0c090e58;
case 0x0c090e5au: goto P_0c090e5a;
case 0x0c090e5cu: goto P_0c090e5c;
case 0x0c090e5eu: goto P_0c090e5e;
case 0x0c090e60u: goto P_0c090e60;
case 0x0c090e62u: goto P_0c090e62;
case 0x0c090e64u: goto P_0c090e64;
case 0x0c090e66u: goto P_0c090e66;
case 0x0c090e68u: goto P_0c090e68;
case 0x0c090e6au: goto P_0c090e6a;
case 0x0c090e6cu: goto P_0c090e6c;
case 0x0c090e6eu: goto P_0c090e6e;
case 0x0c090e70u: goto P_0c090e70;
case 0x0c090e72u: goto P_0c090e72;
case 0x0c090e74u: goto P_0c090e74;
case 0x0c090e76u: goto P_0c090e76;
case 0x0c090e78u: goto P_0c090e78;
case 0x0c090e7au: goto P_0c090e7a;
case 0x0c090e7cu: goto P_0c090e7c;
case 0x0c090e7eu: goto P_0c090e7e;
case 0x0c090e80u: goto P_0c090e80;
case 0x0c090e82u: goto P_0c090e82;
case 0x0c090e84u: goto P_0c090e84;
case 0x0c090e86u: goto P_0c090e86;
case 0x0c090e88u: goto P_0c090e88;
case 0x0c090e8au: goto P_0c090e8a;
case 0x0c090e8cu: goto P_0c090e8c;
case 0x0c090e8eu: goto P_0c090e8e;
case 0x0c090e90u: goto P_0c090e90;
case 0x0c090e92u: goto P_0c090e92;
case 0x0c090e94u: goto P_0c090e94;
case 0x0c090e96u: goto P_0c090e96;
case 0x0c090e98u: goto P_0c090e98;
case 0x0c090e9au: goto P_0c090e9a;
case 0x0c090e9cu: goto P_0c090e9c;
case 0x0c090e9eu: goto P_0c090e9e;
case 0x0c090ea0u: goto P_0c090ea0;
case 0x0c090ea2u: goto P_0c090ea2;
case 0x0c090ea4u: goto P_0c090ea4;
case 0x0c090ea6u: goto P_0c090ea6;
case 0x0c090ea8u: goto P_0c090ea8;
case 0x0c090eaau: goto P_0c090eaa;
case 0x0c090eacu: goto P_0c090eac;
case 0x0c090eaeu: goto P_0c090eae;
case 0x0c090eb0u: goto P_0c090eb0;
case 0x0c090eb2u: goto P_0c090eb2;
case 0x0c090eb4u: goto P_0c090eb4;
case 0x0c090eb6u: goto P_0c090eb6;
case 0x0c090eb8u: goto P_0c090eb8;
case 0x0c090ebau: goto P_0c090eba;
case 0x0c090ebcu: goto P_0c090ebc;
case 0x0c090ebeu: goto P_0c090ebe;
case 0x0c090ec0u: goto P_0c090ec0;
case 0x0c090ec2u: goto P_0c090ec2;
case 0x0c090ec4u: goto P_0c090ec4;
case 0x0c090ec6u: goto P_0c090ec6;
case 0x0c090ec8u: goto P_0c090ec8;
case 0x0c090ecau: goto P_0c090eca;
case 0x0c090eccu: goto P_0c090ecc;
case 0x0c090eceu: goto P_0c090ece;
case 0x0c090ed0u: goto P_0c090ed0;
case 0x0c090ed2u: goto P_0c090ed2;
case 0x0c090ed4u: goto P_0c090ed4;
case 0x0c090ed6u: goto P_0c090ed6;
case 0x0c090ed8u: goto P_0c090ed8;
case 0x0c090edau: goto P_0c090eda;
case 0x0c090edcu: goto P_0c090edc;
case 0x0c090edeu: goto P_0c090ede;
case 0x0c090ee0u: goto P_0c090ee0;
case 0x0c090ee2u: goto P_0c090ee2;
case 0x0c090ee4u: goto P_0c090ee4;
case 0x0c090ee6u: goto P_0c090ee6;
case 0x0c090ee8u: goto P_0c090ee8;
case 0x0c090eeau: goto P_0c090eea;
case 0x0c090eecu: goto P_0c090eec;
case 0x0c090eeeu: goto P_0c090eee;
case 0x0c090ef0u: goto P_0c090ef0;
case 0x0c090ef2u: goto P_0c090ef2;
case 0x0c090ef4u: goto P_0c090ef4;
case 0x0c090ef6u: goto P_0c090ef6;
case 0x0c090ef8u: goto P_0c090ef8;
case 0x0c090efau: goto P_0c090efa;
case 0x0c090efcu: goto P_0c090efc;
case 0x0c090efeu: goto P_0c090efe;
case 0x0c090f00u: goto P_0c090f00;
case 0x0c090f02u: goto P_0c090f02;
case 0x0c090f04u: goto P_0c090f04;
case 0x0c090f06u: goto P_0c090f06;
case 0x0c090f08u: goto P_0c090f08;
case 0x0c090f0au: goto P_0c090f0a;
case 0x0c090f0cu: goto P_0c090f0c;
case 0x0c090f0eu: goto P_0c090f0e;
case 0x0c090f10u: goto P_0c090f10;
case 0x0c090f12u: goto P_0c090f12;
case 0x0c090f14u: goto P_0c090f14;
case 0x0c090f16u: goto P_0c090f16;
case 0x0c090f18u: goto P_0c090f18;
case 0x0c090f1au: goto P_0c090f1a;
case 0x0c090f1cu: goto P_0c090f1c;
case 0x0c090f1eu: goto P_0c090f1e;
case 0x0c090f20u: goto P_0c090f20;
case 0x0c090f22u: goto P_0c090f22;
case 0x0c090f24u: goto P_0c090f24;
case 0x0c090f26u: goto P_0c090f26;
case 0x0c090f28u: goto P_0c090f28;
case 0x0c090f2au: goto P_0c090f2a;
case 0x0c090f2cu: goto P_0c090f2c;
case 0x0c090f2eu: goto P_0c090f2e;
case 0x0c090f30u: goto P_0c090f30;
case 0x0c090f32u: goto P_0c090f32;
case 0x0c090f34u: goto P_0c090f34;
case 0x0c090f36u: goto P_0c090f36;
case 0x0c090f38u: goto P_0c090f38;
case 0x0c090f3au: goto P_0c090f3a;
case 0x0c090f3cu: goto P_0c090f3c;
case 0x0c0910bcu: goto P_0c0910bc;
case 0x0c0910beu: goto P_0c0910be;
case 0x0c0910c0u: goto P_0c0910c0;
case 0x0c0910c2u: goto P_0c0910c2;
case 0x0c0910c4u: goto P_0c0910c4;
case 0x0c0910c6u: goto P_0c0910c6;
case 0x0c0910c8u: goto P_0c0910c8;
case 0x0c0910cau: goto P_0c0910ca;
case 0x0c0910ccu: goto P_0c0910cc;
case 0x0c0910ceu: goto P_0c0910ce;
case 0x0c0910d0u: goto P_0c0910d0;
case 0x0c0910d2u: goto P_0c0910d2;
case 0x0c0910d4u: goto P_0c0910d4;
case 0x0c0910d6u: goto P_0c0910d6;
case 0x0c0910d8u: goto P_0c0910d8;
case 0x0c0910dau: goto P_0c0910da;
case 0x0c0910dcu: goto P_0c0910dc;
case 0x0c0910deu: goto P_0c0910de;
case 0x0c0910e0u: goto P_0c0910e0;
case 0x0c0910e2u: goto P_0c0910e2;
case 0x0c0910e4u: goto P_0c0910e4;
case 0x0c0910e6u: goto P_0c0910e6;
case 0x0c0910e8u: goto P_0c0910e8;
case 0x0c0910eau: goto P_0c0910ea;
case 0x0c0910ecu: goto P_0c0910ec;
case 0x0c0910eeu: goto P_0c0910ee;
case 0x0c0910f0u: goto P_0c0910f0;
case 0x0c0910f2u: goto P_0c0910f2;
case 0x0c0910f4u: goto P_0c0910f4;
case 0x0c0910f6u: goto P_0c0910f6;
case 0x0c0910f8u: goto P_0c0910f8;
case 0x0c0910fau: goto P_0c0910fa;
case 0x0c0910fcu: goto P_0c0910fc;
case 0x0c0910feu: goto P_0c0910fe;
case 0x0c091100u: goto P_0c091100;
case 0x0c091102u: goto P_0c091102;
case 0x0c091104u: goto P_0c091104;
case 0x0c091106u: goto P_0c091106;
case 0x0c091108u: goto P_0c091108;
case 0x0c09110au: goto P_0c09110a;
case 0x0c09110cu: goto P_0c09110c;
case 0x0c09110eu: goto P_0c09110e;
case 0x0c091110u: goto P_0c091110;
case 0x0c091112u: goto P_0c091112;
case 0x0c091114u: goto P_0c091114;
case 0x0c091116u: goto P_0c091116;
case 0x0c091118u: goto P_0c091118;
case 0x0c09111au: goto P_0c09111a;
case 0x0c09111cu: goto P_0c09111c;
case 0x0c09111eu: goto P_0c09111e;
case 0x0c091120u: goto P_0c091120;
case 0x0c091122u: goto P_0c091122;
case 0x0c091124u: goto P_0c091124;
case 0x0c091126u: goto P_0c091126;
case 0x0c091128u: goto P_0c091128;
case 0x0c09112au: goto P_0c09112a;
case 0x0c09112cu: goto P_0c09112c;
case 0x0c09112eu: goto P_0c09112e;
case 0x0c091130u: goto P_0c091130;
case 0x0c091132u: goto P_0c091132;
case 0x0c091134u: goto P_0c091134;
case 0x0c091136u: goto P_0c091136;
case 0x0c091138u: goto P_0c091138;
case 0x0c09113au: goto P_0c09113a;
case 0x0c09113cu: goto P_0c09113c;
case 0x0c09113eu: goto P_0c09113e;
case 0x0c091140u: goto P_0c091140;
case 0x0c091142u: goto P_0c091142;
case 0x0c091144u: goto P_0c091144;
case 0x0c091146u: goto P_0c091146;
case 0x0c091148u: goto P_0c091148;
case 0x0c09114au: goto P_0c09114a;
case 0x0c09114cu: goto P_0c09114c;
case 0x0c09114eu: goto P_0c09114e;
case 0x0c091150u: goto P_0c091150;
case 0x0c091152u: goto P_0c091152;
case 0x0c091154u: goto P_0c091154;
case 0x0c091156u: goto P_0c091156;
case 0x0c091158u: goto P_0c091158;
case 0x0c09115au: goto P_0c09115a;
case 0x0c09115cu: goto P_0c09115c;
case 0x0c09115eu: goto P_0c09115e;
case 0x0c091160u: goto P_0c091160;
case 0x0c091162u: goto P_0c091162;
case 0x0c091164u: goto P_0c091164;
case 0x0c091166u: goto P_0c091166;
case 0x0c091168u: goto P_0c091168;
case 0x0c09116au: goto P_0c09116a;
case 0x0c09116cu: goto P_0c09116c;
case 0x0c09116eu: goto P_0c09116e;
case 0x0c091170u: goto P_0c091170;
case 0x0c091172u: goto P_0c091172;
case 0x0c091174u: goto P_0c091174;
case 0x0c091176u: goto P_0c091176;
case 0x0c091178u: goto P_0c091178;
case 0x0c09117au: goto P_0c09117a;
case 0x0c09117cu: goto P_0c09117c;
case 0x0c09117eu: goto P_0c09117e;
case 0x0c091180u: goto P_0c091180;
case 0x0c091182u: goto P_0c091182;
case 0x0c091184u: goto P_0c091184;
case 0x0c091186u: goto P_0c091186;
case 0x0c091188u: goto P_0c091188;
case 0x0c09118au: goto P_0c09118a;
case 0x0c09118cu: goto P_0c09118c;
case 0x0c09118eu: goto P_0c09118e;
case 0x0c091190u: goto P_0c091190;
case 0x0c091192u: goto P_0c091192;
case 0x0c091194u: goto P_0c091194;
case 0x0c091196u: goto P_0c091196;
case 0x0c091198u: goto P_0c091198;
case 0x0c09119au: goto P_0c09119a;
case 0x0c09119cu: goto P_0c09119c;
case 0x0c09119eu: goto P_0c09119e;
case 0x0c0911a0u: goto P_0c0911a0;
case 0x0c0911a2u: goto P_0c0911a2;
case 0x0c0911a4u: goto P_0c0911a4;
case 0x0c0911a6u: goto P_0c0911a6;
case 0x0c0911a8u: goto P_0c0911a8;
case 0x0c0911aau: goto P_0c0911aa;
case 0x0c0911acu: goto P_0c0911ac;
case 0x0c0911aeu: goto P_0c0911ae;
case 0x0c0911b0u: goto P_0c0911b0;
case 0x0c0911b2u: goto P_0c0911b2;
case 0x0c0911b4u: goto P_0c0911b4;
case 0x0c0911b6u: goto P_0c0911b6;
case 0x0c0911f0u: goto P_0c0911f0;
case 0x0c0911f2u: goto P_0c0911f2;
case 0x0c0911f4u: goto P_0c0911f4;
case 0x0c0911f6u: goto P_0c0911f6;
case 0x0c0911f8u: goto P_0c0911f8;
case 0x0c0911fau: goto P_0c0911fa;
case 0x0c0911fcu: goto P_0c0911fc;
case 0x0c0911feu: goto P_0c0911fe;
case 0x0c091200u: goto P_0c091200;
case 0x0c091202u: goto P_0c091202;
case 0x0c091204u: goto P_0c091204;
case 0x0c091206u: goto P_0c091206;
case 0x0c091208u: goto P_0c091208;
case 0x0c09120au: goto P_0c09120a;
case 0x0c09120cu: goto P_0c09120c;
case 0x0c09120eu: goto P_0c09120e;
case 0x0c091210u: goto P_0c091210;
case 0x0c091212u: goto P_0c091212;
case 0x0c091214u: goto P_0c091214;
case 0x0c091216u: goto P_0c091216;
case 0x0c091218u: goto P_0c091218;
case 0x0c09121au: goto P_0c09121a;
case 0x0c09121cu: goto P_0c09121c;
case 0x0c09121eu: goto P_0c09121e;
case 0x0c091220u: goto P_0c091220;
case 0x0c091222u: goto P_0c091222;
case 0x0c091224u: goto P_0c091224;
case 0x0c091226u: goto P_0c091226;
case 0x0c091228u: goto P_0c091228;
case 0x0c09122au: goto P_0c09122a;
case 0x0c09122cu: goto P_0c09122c;
case 0x0c09122eu: goto P_0c09122e;
case 0x0c091230u: goto P_0c091230;
case 0x0c091232u: goto P_0c091232;
case 0x0c091234u: goto P_0c091234;
case 0x0c091236u: goto P_0c091236;
case 0x0c091238u: goto P_0c091238;
case 0x0c09123au: goto P_0c09123a;
case 0x0c09123cu: goto P_0c09123c;
case 0x0c09123eu: goto P_0c09123e;
case 0x0c091240u: goto P_0c091240;
case 0x0c091242u: goto P_0c091242;
case 0x0c091244u: goto P_0c091244;
case 0x0c091246u: goto P_0c091246;
case 0x0c091248u: goto P_0c091248;
case 0x0c09124au: goto P_0c09124a;
case 0x0c09124cu: goto P_0c09124c;
case 0x0c09124eu: goto P_0c09124e;
case 0x0c091250u: goto P_0c091250;
case 0x0c091252u: goto P_0c091252;
case 0x0c091254u: goto P_0c091254;
case 0x0c091256u: goto P_0c091256;
case 0x0c091258u: goto P_0c091258;
case 0x0c09125au: goto P_0c09125a;
case 0x0c09125cu: goto P_0c09125c;
case 0x0c09125eu: goto P_0c09125e;
case 0x0c091260u: goto P_0c091260;
case 0x0c091262u: goto P_0c091262;
case 0x0c091264u: goto P_0c091264;
case 0x0c091266u: goto P_0c091266;
case 0x0c091268u: goto P_0c091268;
case 0x0c09126au: goto P_0c09126a;
case 0x0c09126cu: goto P_0c09126c;
case 0x0c09126eu: goto P_0c09126e;
case 0x0c091270u: goto P_0c091270;
case 0x0c091272u: goto P_0c091272;
case 0x0c091274u: goto P_0c091274;
case 0x0c091276u: goto P_0c091276;
case 0x0c091278u: goto P_0c091278;
case 0x0c09127au: goto P_0c09127a;
case 0x0c09127cu: goto P_0c09127c;
case 0x0c09127eu: goto P_0c09127e;
case 0x0c091280u: goto P_0c091280;
case 0x0c091282u: goto P_0c091282;
case 0x0c091284u: goto P_0c091284;
case 0x0c091286u: goto P_0c091286;
case 0x0c091288u: goto P_0c091288;
case 0x0c09128au: goto P_0c09128a;
case 0x0c09128cu: goto P_0c09128c;
case 0x0c09128eu: goto P_0c09128e;
case 0x0c091290u: goto P_0c091290;
case 0x0c091292u: goto P_0c091292;
case 0x0c091294u: goto P_0c091294;
case 0x0c091296u: goto P_0c091296;
case 0x0c091298u: goto P_0c091298;
case 0x0c09129au: goto P_0c09129a;
case 0x0c09129cu: goto P_0c09129c;
case 0x0c09129eu: goto P_0c09129e;
case 0x0c0912a0u: goto P_0c0912a0;
case 0x0c0912a2u: goto P_0c0912a2;
case 0x0c0912a4u: goto P_0c0912a4;
case 0x0c0912a6u: goto P_0c0912a6;
case 0x0c0912a8u: goto P_0c0912a8;
case 0x0c0912aau: goto P_0c0912aa;
case 0x0c0912acu: goto P_0c0912ac;
case 0x0c0912aeu: goto P_0c0912ae;
case 0x0c0912b0u: goto P_0c0912b0;
case 0x0c0912b2u: goto P_0c0912b2;
case 0x0c0912b4u: goto P_0c0912b4;
case 0x0c0912b6u: goto P_0c0912b6;
case 0x0c0912b8u: goto P_0c0912b8;
case 0x0c0912bau: goto P_0c0912ba;
case 0x0c0912bcu: goto P_0c0912bc;
case 0x0c0912beu: goto P_0c0912be;
case 0x0c0912c0u: goto P_0c0912c0;
case 0x0c0912c2u: goto P_0c0912c2;
case 0x0c0912c4u: goto P_0c0912c4;
case 0x0c0912c6u: goto P_0c0912c6;
case 0x0c0912c8u: goto P_0c0912c8;
case 0x0c0912cau: goto P_0c0912ca;
case 0x0c0912ccu: goto P_0c0912cc;
case 0x0c0912ceu: goto P_0c0912ce;
case 0x0c0912d0u: goto P_0c0912d0;
case 0x0c0912d2u: goto P_0c0912d2;
case 0x0c0912d4u: goto P_0c0912d4;
case 0x0c0912d6u: goto P_0c0912d6;
case 0x0c0912d8u: goto P_0c0912d8;
case 0x0c0912dau: goto P_0c0912da;
case 0x0c0912dcu: goto P_0c0912dc;
case 0x0c0912deu: goto P_0c0912de;
case 0x0c0912e0u: goto P_0c0912e0;
case 0x0c0c863cu: goto P_0c0c863c;
case 0x0c0c863eu: goto P_0c0c863e;
default: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!s->lost_pc) s->lost_pc=target; if(!vf3_matrix_family(target,s,ram)) return 0; return 1;
}
P_0c06d70a: /* original 000b, guest PC 0x0c06d70a */
if(!s->budget--) { s->failed_pc=0x0c06d70au; return 0; }
target=r[16];
s->pc=target; return ram->oob==0;
P_0c06d70c: /* original 0009, guest PC 0x0c06d70c */
if(!s->budget--) { s->failed_pc=0x0c06d70cu; return 0; }
goto P_0c06d70e;
P_0c06d70e: /* original 000b, guest PC 0x0c06d70e */
if(!s->budget--) { s->failed_pc=0x0c06d70eu; return 0; }
target=r[16];
s->pc=target; return ram->oob==0;
P_0c06d710: /* original 0009, guest PC 0x0c06d710 */
if(!s->budget--) { s->failed_pc=0x0c06d710u; return 0; }
if(!vf3_matrix_family(0x0c06d712u,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c06d712u; return 0; } return 1;
P_0c06d716: /* original 000b, guest PC 0x0c06d716 */
if(!s->budget--) { s->failed_pc=0x0c06d716u; return 0; }
target=r[16];
s->pc=target; return ram->oob==0;
P_0c06d718: /* original 0009, guest PC 0x0c06d718 */
if(!s->budget--) { s->failed_pc=0x0c06d718u; return 0; }
if(!vf3_matrix_family(0x0c06d71au,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c06d71au; return 0; } return 1;
P_0c06d73c: /* original d354, guest PC 0x0c06d73c */
if(!s->budget--) { s->failed_pc=0x0c06d73cu; return 0; }
r[3]=read(ram,0x0c06d890u,4);
goto P_0c06d73e;
P_0c06d73e: /* original e010, guest PC 0x0c06d73e */
if(!s->budget--) { s->failed_pc=0x0c06d73eu; return 0; }
r[0]=0x00000010u;
goto P_0c06d740;
P_0c06d740: /* original f48d, guest PC 0x0c06d740 */
if(!s->budget--) { s->failed_pc=0x0c06d740u; return 0; }
fr[4]=0;
goto P_0c06d742;
P_0c06d742: /* original e211, guest PC 0x0c06d742 */
if(!s->budget--) { s->failed_pc=0x0c06d742u; return 0; }
r[2]=0x00000011u;
goto P_0c06d744;
P_0c06d744: /* original 6432, guest PC 0x0c06d744 */
if(!s->budget--) { s->failed_pc=0x0c06d744u; return 0; }
tmp=read(ram,r[3],4);
r[4]=tmp;
goto P_0c06d746;
P_0c06d746: /* original f447, guest PC 0x0c06d746 */
if(!s->budget--) { s->failed_pc=0x0c06d746u; return 0; }
vf3_matrix_store(s,ram,4,r[4]+r[0]);
goto P_0c06d748;
P_0c06d748: /* original c752, guest PC 0x0c06d748 */
if(!s->budget--) { s->failed_pc=0x0c06d748u; return 0; }
r[0]=code_base|0x0006d894u;
goto P_0c06d74a;
P_0c06d74a: /* original f408, guest PC 0x0c06d74a */
if(!s->budget--) { s->failed_pc=0x0c06d74au; return 0; }
vf3_matrix_load(s,ram,4,r[0]);
goto P_0c06d74c;
P_0c06d74c: /* original e014, guest PC 0x0c06d74c */
if(!s->budget--) { s->failed_pc=0x0c06d74cu; return 0; }
r[0]=0x00000014u;
goto P_0c06d74e;
P_0c06d74e: /* original f447, guest PC 0x0c06d74e */
if(!s->budget--) { s->failed_pc=0x0c06d74eu; return 0; }
vf3_matrix_store(s,ram,4,r[4]+r[0]);
goto P_0c06d750;
P_0c06d750: /* original c751, guest PC 0x0c06d750 */
if(!s->budget--) { s->failed_pc=0x0c06d750u; return 0; }
r[0]=code_base|0x0006d898u;
goto P_0c06d752;
P_0c06d752: /* original f408, guest PC 0x0c06d752 */
if(!s->budget--) { s->failed_pc=0x0c06d752u; return 0; }
vf3_matrix_load(s,ram,4,r[0]);
goto P_0c06d754;
P_0c06d754: /* original e018, guest PC 0x0c06d754 */
if(!s->budget--) { s->failed_pc=0x0c06d754u; return 0; }
r[0]=0x00000018u;
goto P_0c06d756;
P_0c06d756: /* original f447, guest PC 0x0c06d756 */
if(!s->budget--) { s->failed_pc=0x0c06d756u; return 0; }
vf3_matrix_store(s,ram,4,r[4]+r[0]);
goto P_0c06d758;
P_0c06d758: /* original e000, guest PC 0x0c06d758 */
if(!s->budget--) { s->failed_pc=0x0c06d758u; return 0; }
r[0]=0x00000000u;
goto P_0c06d75a;
P_0c06d75a: /* original 814e, guest PC 0x0c06d75a */
if(!s->budget--) { s->failed_pc=0x0c06d75au; return 0; }
write(ram,r[4]+28,r[0],2);
goto P_0c06d75c;
P_0c06d75c: /* original e001, guest PC 0x0c06d75c */
if(!s->budget--) { s->failed_pc=0x0c06d75cu; return 0; }
r[0]=0x00000001u;
goto P_0c06d75e;
P_0c06d75e: /* original 814f, guest PC 0x0c06d75e */
if(!s->budget--) { s->failed_pc=0x0c06d75eu; return 0; }
write(ram,r[4]+30,r[0],2);
goto P_0c06d760;
P_0c06d760: /* original 6042, guest PC 0x0c06d760 */
if(!s->budget--) { s->failed_pc=0x0c06d760u; return 0; }
tmp=read(ram,r[4],4);
r[0]=tmp;
goto P_0c06d762;
P_0c06d762: /* original cb02, guest PC 0x0c06d762 */
if(!s->budget--) { s->failed_pc=0x0c06d762u; return 0; }
r[0]|=2u;
goto P_0c06d764;
P_0c06d764: /* original 2402, guest PC 0x0c06d764 */
if(!s->budget--) { s->failed_pc=0x0c06d764u; return 0; }
write(ram,r[4],r[0],4);
goto P_0c06d766;
P_0c06d766: /* original 9089, guest PC 0x0c06d766 */
if(!s->budget--) { s->failed_pc=0x0c06d766u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c06d87cu,2);
goto P_0c06d768;
P_0c06d768: /* original 000b, guest PC 0x0c06d768 */
if(!s->budget--) { s->failed_pc=0x0c06d768u; return 0; }
target=r[16];
write(ram,r[4]+r[0],r[2],1);
s->pc=target; return ram->oob==0;
P_0c06d76a: /* original 0424, guest PC 0x0c06d76a */
if(!s->budget--) { s->failed_pc=0x0c06d76au; return 0; }
write(ram,r[4]+r[0],r[2],1);
goto P_0c06d76c;
P_0c06d76c: /* original 000b, guest PC 0x0c06d76c */
if(!s->budget--) { s->failed_pc=0x0c06d76cu; return 0; }
target=r[16];
s->pc=target; return ram->oob==0;
P_0c06d76e: /* original 0009, guest PC 0x0c06d76e */
if(!s->budget--) { s->failed_pc=0x0c06d76eu; return 0; }
if(!vf3_matrix_family(0x0c06d770u,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c06d770u; return 0; } return 1;
P_0c08f548: /* original 2fe6, guest PC 0x0c08f548 */
if(!s->budget--) { s->failed_pc=0x0c08f548u; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c08f54a;
P_0c08f54a: /* original 6e43, guest PC 0x0c08f54a */
if(!s->budget--) { s->failed_pc=0x0c08f54au; return 0; }
r[14]=r[4];
goto P_0c08f54c;
P_0c08f54c: /* original 2fd6, guest PC 0x0c08f54c */
if(!s->budget--) { s->failed_pc=0x0c08f54cu; return 0; }
tmp=r[13]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c08f54e;
P_0c08f54e: /* original 6d53, guest PC 0x0c08f54e */
if(!s->budget--) { s->failed_pc=0x0c08f54eu; return 0; }
r[13]=r[5];
goto P_0c08f550;
P_0c08f550: /* original 4f22, guest PC 0x0c08f550 */
if(!s->budget--) { s->failed_pc=0x0c08f550u; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c08f552;
P_0c08f552: /* original 939f, guest PC 0x0c08f552 */
if(!s->budget--) { s->failed_pc=0x0c08f552u; return 0; }
r[3]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c08f694u,2);
goto P_0c08f554;
P_0c08f554: /* original 7ff8, guest PC 0x0c08f554 */
if(!s->budget--) { s->failed_pc=0x0c08f554u; return 0; }
r[15]+=0xfffffff8u;
goto P_0c08f556;
P_0c08f556: /* original 33ec, guest PC 0x0c08f556 */
if(!s->budget--) { s->failed_pc=0x0c08f556u; return 0; }
r[3]+=r[14];
goto P_0c08f558;
P_0c08f558: /* original 2f32, guest PC 0x0c08f558 */
if(!s->budget--) { s->failed_pc=0x0c08f558u; return 0; }
write(ram,r[15],r[3],4);
goto P_0c08f55a;
P_0c08f55a: /* original 929c, guest PC 0x0c08f55a */
if(!s->budget--) { s->failed_pc=0x0c08f55au; return 0; }
r[2]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c08f696u,2);
goto P_0c08f55c;
P_0c08f55c: /* original 32ec, guest PC 0x0c08f55c */
if(!s->budget--) { s->failed_pc=0x0c08f55cu; return 0; }
r[2]+=r[14];
goto P_0c08f55e;
P_0c08f55e: /* original 1f21, guest PC 0x0c08f55e */
if(!s->budget--) { s->failed_pc=0x0c08f55eu; return 0; }
write(ram,r[15]+4,r[2],4);
goto P_0c08f560;
P_0c08f560: /* original f4d8, guest PC 0x0c08f560 */
if(!s->budget--) { s->failed_pc=0x0c08f560u; return 0; }
vf3_matrix_load(s,ram,4,r[13]);
goto P_0c08f562;
P_0c08f562: /* original f38d, guest PC 0x0c08f562 */
if(!s->budget--) { s->failed_pc=0x0c08f562u; return 0; }
fr[3]=0;
goto P_0c08f564;
P_0c08f564: /* original f345, guest PC 0x0c08f564 */
if(!s->budget--) { s->failed_pc=0x0c08f564u; return 0; }
r[17]=(r[17]&~1u)|((as_float(fr[3])>as_float(fr[4]))!=0);
goto P_0c08f566;
P_0c08f566: /* original 8907, guest PC 0x0c08f566 */
if(!s->budget--) { s->failed_pc=0x0c08f566u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c08f578; }
goto P_0c08f568;
P_0c08f568: /* original 9096, guest PC 0x0c08f568 */
if(!s->budget--) { s->failed_pc=0x0c08f568u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c08f698u,2);
goto P_0c08f56a;
P_0c08f56a: /* original 04ee, guest PC 0x0c08f56a */
if(!s->budget--) { s->failed_pc=0x0c08f56au; return 0; }
r[4]=read(ram,r[14]+r[0],4);
goto P_0c08f56c;
P_0c08f56c: /* original 14d2, guest PC 0x0c08f56c */
if(!s->budget--) { s->failed_pc=0x0c08f56cu; return 0; }
write(ram,r[4]+8,r[13],4);
goto P_0c08f56e;
P_0c08f56e: /* original 55f1, guest PC 0x0c08f56e */
if(!s->budget--) { s->failed_pc=0x0c08f56eu; return 0; }
r[5]=read(ram,r[15]+4,4);
goto P_0c08f570;
P_0c08f570: /* original bf9d, guest PC 0x0c08f570 */
if(!s->budget--) { s->failed_pc=0x0c08f570u; return 0; }
target=code_base|0x0c08f4aeu; r[16]=code_base|0x0c08f574u;
tmp=read(ram,r[15],4);
r[4]=tmp;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c08f574u) { target=s->pc; goto dispatch; }
goto P_0c08f574;
P_0c08f572: /* original 64f2, guest PC 0x0c08f572 */
if(!s->budget--) { s->failed_pc=0x0c08f572u; return 0; }
tmp=read(ram,r[15],4);
r[4]=tmp;
goto P_0c08f574;
P_0c08f574: /* original aff4, guest PC 0x0c08f574 */
if(!s->budget--) { s->failed_pc=0x0c08f574u; return 0; }
r[13]+=0x00000020u;
goto P_0c08f560;
P_0c08f576: /* original 7d20, guest PC 0x0c08f576 */
if(!s->budget--) { s->failed_pc=0x0c08f576u; return 0; }
r[13]+=0x00000020u;
goto P_0c08f578;
P_0c08f578: /* original 7f08, guest PC 0x0c08f578 */
if(!s->budget--) { s->failed_pc=0x0c08f578u; return 0; }
r[15]+=0x00000008u;
goto P_0c08f57a;
P_0c08f57a: /* original 4f26, guest PC 0x0c08f57a */
if(!s->budget--) { s->failed_pc=0x0c08f57au; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c08f57c;
P_0c08f57c: /* original 6df6, guest PC 0x0c08f57c */
if(!s->budget--) { s->failed_pc=0x0c08f57cu; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[13]=tmp;
goto P_0c08f57e;
P_0c08f57e: /* original 000b, guest PC 0x0c08f57e */
if(!s->budget--) { s->failed_pc=0x0c08f57eu; return 0; }
target=r[16];
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
s->pc=target; return ram->oob==0;
P_0c08f580: /* original 6ef6, guest PC 0x0c08f580 */
if(!s->budget--) { s->failed_pc=0x0c08f580u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
if(!vf3_matrix_family(0x0c08f582u,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c08f582u; return 0; } return 1;
P_0c08f5be: /* original 2fe6, guest PC 0x0c08f5be */
if(!s->budget--) { s->failed_pc=0x0c08f5beu; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c08f5c0;
P_0c08f5c0: /* original 6e43, guest PC 0x0c08f5c0 */
if(!s->budget--) { s->failed_pc=0x0c08f5c0u; return 0; }
r[14]=r[4];
if(!vf3_matrix_family(0x0c08f5c2u,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c08f5c2u; return 0; } return 1;
P_0c090e10: /* original 2fe6, guest PC 0x0c090e10 */
if(!s->budget--) { s->failed_pc=0x0c090e10u; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c090e12;
P_0c090e12: /* original 2fd6, guest PC 0x0c090e12 */
if(!s->budget--) { s->failed_pc=0x0c090e12u; return 0; }
tmp=r[13]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c090e14;
P_0c090e14: /* original 4f22, guest PC 0x0c090e14 */
if(!s->budget--) { s->failed_pc=0x0c090e14u; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c090e16;
P_0c090e16: /* original d34b, guest PC 0x0c090e16 */
if(!s->budget--) { s->failed_pc=0x0c090e16u; return 0; }
r[3]=read(ram,0x0c090f44u,4);
goto P_0c090e18;
P_0c090e18: /* original 430b, guest PC 0x0c090e18 */
if(!s->budget--) { s->failed_pc=0x0c090e18u; return 0; }
target=r[3];
r[16]=code_base|0x0c090e1cu;
r[14]=r[4];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e1cu) { target=s->pc; goto dispatch; }
goto P_0c090e1c;
P_0c090e1a: /* original 6e43, guest PC 0x0c090e1a */
if(!s->budget--) { s->failed_pc=0x0c090e1au; return 0; }
r[14]=r[4];
goto P_0c090e1c;
P_0c090e1c: /* original d24a, guest PC 0x0c090e1c */
if(!s->budget--) { s->failed_pc=0x0c090e1cu; return 0; }
r[2]=read(ram,0x0c090f48u,4);
goto P_0c090e1e;
P_0c090e1e: /* original 420b, guest PC 0x0c090e1e */
if(!s->budget--) { s->failed_pc=0x0c090e1eu; return 0; }
target=r[2];
r[16]=code_base|0x0c090e22u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e22u) { target=s->pc; goto dispatch; }
goto P_0c090e22;
P_0c090e20: /* original 64e3, guest PC 0x0c090e20 */
if(!s->budget--) { s->failed_pc=0x0c090e20u; return 0; }
r[4]=r[14];
goto P_0c090e22;
P_0c090e22: /* original bed7, guest PC 0x0c090e22 */
if(!s->budget--) { s->failed_pc=0x0c090e22u; return 0; }
target=code_base|0x0c090bd4u; r[16]=code_base|0x0c090e26u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e26u) { target=s->pc; goto dispatch; }
goto P_0c090e26;
P_0c090e24: /* original 64e3, guest PC 0x0c090e24 */
if(!s->budget--) { s->failed_pc=0x0c090e24u; return 0; }
r[4]=r[14];
goto P_0c090e26;
P_0c090e26: /* original d249, guest PC 0x0c090e26 */
if(!s->budget--) { s->failed_pc=0x0c090e26u; return 0; }
r[2]=read(ram,0x0c090f4cu,4);
goto P_0c090e28;
P_0c090e28: /* original 420b, guest PC 0x0c090e28 */
if(!s->budget--) { s->failed_pc=0x0c090e28u; return 0; }
target=r[2];
r[16]=code_base|0x0c090e2cu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e2cu) { target=s->pc; goto dispatch; }
goto P_0c090e2c;
P_0c090e2a: /* original 64e3, guest PC 0x0c090e2a */
if(!s->budget--) { s->failed_pc=0x0c090e2au; return 0; }
r[4]=r[14];
goto P_0c090e2c;
P_0c090e2c: /* original d348, guest PC 0x0c090e2c */
if(!s->budget--) { s->failed_pc=0x0c090e2cu; return 0; }
r[3]=read(ram,0x0c090f50u,4);
goto P_0c090e2e;
P_0c090e2e: /* original 430b, guest PC 0x0c090e2e */
if(!s->budget--) { s->failed_pc=0x0c090e2eu; return 0; }
target=r[3];
r[16]=code_base|0x0c090e32u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e32u) { target=s->pc; goto dispatch; }
goto P_0c090e32;
P_0c090e30: /* original 64e3, guest PC 0x0c090e30 */
if(!s->budget--) { s->failed_pc=0x0c090e30u; return 0; }
r[4]=r[14];
goto P_0c090e32;
P_0c090e32: /* original d248, guest PC 0x0c090e32 */
if(!s->budget--) { s->failed_pc=0x0c090e32u; return 0; }
r[2]=read(ram,0x0c090f54u,4);
goto P_0c090e34;
P_0c090e34: /* original 420b, guest PC 0x0c090e34 */
if(!s->budget--) { s->failed_pc=0x0c090e34u; return 0; }
target=r[2];
r[16]=code_base|0x0c090e38u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e38u) { target=s->pc; goto dispatch; }
goto P_0c090e38;
P_0c090e36: /* original 64e3, guest PC 0x0c090e36 */
if(!s->budget--) { s->failed_pc=0x0c090e36u; return 0; }
r[4]=r[14];
goto P_0c090e38;
P_0c090e38: /* original b8ca, guest PC 0x0c090e38 */
if(!s->budget--) { s->failed_pc=0x0c090e38u; return 0; }
target=code_base|0x0c08ffd0u; r[16]=code_base|0x0c090e3cu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e3cu) { target=s->pc; goto dispatch; }
goto P_0c090e3c;
P_0c090e3a: /* original 64e3, guest PC 0x0c090e3a */
if(!s->budget--) { s->failed_pc=0x0c090e3au; return 0; }
r[4]=r[14];
goto P_0c090e3c;
P_0c090e3c: /* original bc3b, guest PC 0x0c090e3c */
if(!s->budget--) { s->failed_pc=0x0c090e3cu; return 0; }
target=code_base|0x0c0906b6u; r[16]=code_base|0x0c090e40u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e40u) { target=s->pc; goto dispatch; }
goto P_0c090e40;
P_0c090e3e: /* original 64e3, guest PC 0x0c090e3e */
if(!s->budget--) { s->failed_pc=0x0c090e3eu; return 0; }
r[4]=r[14];
goto P_0c090e40;
P_0c090e40: /* original d345, guest PC 0x0c090e40 */
if(!s->budget--) { s->failed_pc=0x0c090e40u; return 0; }
r[3]=read(ram,0x0c090f58u,4);
goto P_0c090e42;
P_0c090e42: /* original 430b, guest PC 0x0c090e42 */
if(!s->budget--) { s->failed_pc=0x0c090e42u; return 0; }
target=r[3];
r[16]=code_base|0x0c090e46u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e46u) { target=s->pc; goto dispatch; }
goto P_0c090e46;
P_0c090e44: /* original 64e3, guest PC 0x0c090e44 */
if(!s->budget--) { s->failed_pc=0x0c090e44u; return 0; }
r[4]=r[14];
goto P_0c090e46;
P_0c090e46: /* original d245, guest PC 0x0c090e46 */
if(!s->budget--) { s->failed_pc=0x0c090e46u; return 0; }
r[2]=read(ram,0x0c090f5cu,4);
goto P_0c090e48;
P_0c090e48: /* original 420b, guest PC 0x0c090e48 */
if(!s->budget--) { s->failed_pc=0x0c090e48u; return 0; }
target=r[2];
r[16]=code_base|0x0c090e4cu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e4cu) { target=s->pc; goto dispatch; }
goto P_0c090e4c;
P_0c090e4a: /* original 64e3, guest PC 0x0c090e4a */
if(!s->budget--) { s->failed_pc=0x0c090e4au; return 0; }
r[4]=r[14];
goto P_0c090e4c;
P_0c090e4c: /* original d33e, guest PC 0x0c090e4c */
if(!s->budget--) { s->failed_pc=0x0c090e4cu; return 0; }
r[3]=read(ram,0x0c090f48u,4);
goto P_0c090e4e;
P_0c090e4e: /* original 430b, guest PC 0x0c090e4e */
if(!s->budget--) { s->failed_pc=0x0c090e4eu; return 0; }
target=r[3];
r[16]=code_base|0x0c090e52u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e52u) { target=s->pc; goto dispatch; }
goto P_0c090e52;
P_0c090e50: /* original 64e3, guest PC 0x0c090e50 */
if(!s->budget--) { s->failed_pc=0x0c090e50u; return 0; }
r[4]=r[14];
goto P_0c090e52;
P_0c090e52: /* original bebf, guest PC 0x0c090e52 */
if(!s->budget--) { s->failed_pc=0x0c090e52u; return 0; }
target=code_base|0x0c090bd4u; r[16]=code_base|0x0c090e56u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e56u) { target=s->pc; goto dispatch; }
goto P_0c090e56;
P_0c090e54: /* original 64e3, guest PC 0x0c090e54 */
if(!s->budget--) { s->failed_pc=0x0c090e54u; return 0; }
r[4]=r[14];
goto P_0c090e56;
P_0c090e56: /* original 50ec, guest PC 0x0c090e56 */
if(!s->budget--) { s->failed_pc=0x0c090e56u; return 0; }
r[0]=read(ram,r[14]+48,4);
goto P_0c090e58;
P_0c090e58: /* original cb04, guest PC 0x0c090e58 */
if(!s->budget--) { s->failed_pc=0x0c090e58u; return 0; }
r[0]|=4u;
goto P_0c090e5a;
P_0c090e5a: /* original 1e0c, guest PC 0x0c090e5a */
if(!s->budget--) { s->failed_pc=0x0c090e5au; return 0; }
write(ram,r[14]+48,r[0],4);
goto P_0c090e5c;
P_0c090e5c: /* original d33b, guest PC 0x0c090e5c */
if(!s->budget--) { s->failed_pc=0x0c090e5cu; return 0; }
r[3]=read(ram,0x0c090f4cu,4);
goto P_0c090e5e;
P_0c090e5e: /* original 430b, guest PC 0x0c090e5e */
if(!s->budget--) { s->failed_pc=0x0c090e5eu; return 0; }
target=r[3];
r[16]=code_base|0x0c090e62u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e62u) { target=s->pc; goto dispatch; }
goto P_0c090e62;
P_0c090e60: /* original 64e3, guest PC 0x0c090e60 */
if(!s->budget--) { s->failed_pc=0x0c090e60u; return 0; }
r[4]=r[14];
goto P_0c090e62;
P_0c090e62: /* original d23b, guest PC 0x0c090e62 */
if(!s->budget--) { s->failed_pc=0x0c090e62u; return 0; }
r[2]=read(ram,0x0c090f50u,4);
goto P_0c090e64;
P_0c090e64: /* original 420b, guest PC 0x0c090e64 */
if(!s->budget--) { s->failed_pc=0x0c090e64u; return 0; }
target=r[2];
r[16]=code_base|0x0c090e68u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e68u) { target=s->pc; goto dispatch; }
goto P_0c090e68;
P_0c090e66: /* original 64e3, guest PC 0x0c090e66 */
if(!s->budget--) { s->failed_pc=0x0c090e66u; return 0; }
r[4]=r[14];
goto P_0c090e68;
P_0c090e68: /* original d33a, guest PC 0x0c090e68 */
if(!s->budget--) { s->failed_pc=0x0c090e68u; return 0; }
r[3]=read(ram,0x0c090f54u,4);
goto P_0c090e6a;
P_0c090e6a: /* original 430b, guest PC 0x0c090e6a */
if(!s->budget--) { s->failed_pc=0x0c090e6au; return 0; }
target=r[3];
r[16]=code_base|0x0c090e6eu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e6eu) { target=s->pc; goto dispatch; }
goto P_0c090e6e;
P_0c090e6c: /* original 64e3, guest PC 0x0c090e6c */
if(!s->budget--) { s->failed_pc=0x0c090e6cu; return 0; }
r[4]=r[14];
goto P_0c090e6e;
P_0c090e6e: /* original b8af, guest PC 0x0c090e6e */
if(!s->budget--) { s->failed_pc=0x0c090e6eu; return 0; }
target=code_base|0x0c08ffd0u; r[16]=code_base|0x0c090e72u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e72u) { target=s->pc; goto dispatch; }
goto P_0c090e72;
P_0c090e70: /* original 64e3, guest PC 0x0c090e70 */
if(!s->budget--) { s->failed_pc=0x0c090e70u; return 0; }
r[4]=r[14];
goto P_0c090e72;
P_0c090e72: /* original bc20, guest PC 0x0c090e72 */
if(!s->budget--) { s->failed_pc=0x0c090e72u; return 0; }
target=code_base|0x0c0906b6u; r[16]=code_base|0x0c090e76u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e76u) { target=s->pc; goto dispatch; }
goto P_0c090e76;
P_0c090e74: /* original 64e3, guest PC 0x0c090e74 */
if(!s->budget--) { s->failed_pc=0x0c090e74u; return 0; }
r[4]=r[14];
goto P_0c090e76;
P_0c090e76: /* original d238, guest PC 0x0c090e76 */
if(!s->budget--) { s->failed_pc=0x0c090e76u; return 0; }
r[2]=read(ram,0x0c090f58u,4);
goto P_0c090e78;
P_0c090e78: /* original 420b, guest PC 0x0c090e78 */
if(!s->budget--) { s->failed_pc=0x0c090e78u; return 0; }
target=r[2];
r[16]=code_base|0x0c090e7cu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e7cu) { target=s->pc; goto dispatch; }
goto P_0c090e7c;
P_0c090e7a: /* original 64e3, guest PC 0x0c090e7a */
if(!s->budget--) { s->failed_pc=0x0c090e7au; return 0; }
r[4]=r[14];
goto P_0c090e7c;
P_0c090e7c: /* original d337, guest PC 0x0c090e7c */
if(!s->budget--) { s->failed_pc=0x0c090e7cu; return 0; }
r[3]=read(ram,0x0c090f5cu,4);
goto P_0c090e7e;
P_0c090e7e: /* original 430b, guest PC 0x0c090e7e */
if(!s->budget--) { s->failed_pc=0x0c090e7eu; return 0; }
target=r[3];
r[16]=code_base|0x0c090e82u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e82u) { target=s->pc; goto dispatch; }
goto P_0c090e82;
P_0c090e80: /* original 64e3, guest PC 0x0c090e80 */
if(!s->budget--) { s->failed_pc=0x0c090e80u; return 0; }
r[4]=r[14];
goto P_0c090e82;
P_0c090e82: /* original d337, guest PC 0x0c090e82 */
if(!s->budget--) { s->failed_pc=0x0c090e82u; return 0; }
r[3]=read(ram,0x0c090f60u,4);
goto P_0c090e84;
P_0c090e84: /* original e50f, guest PC 0x0c090e84 */
if(!s->budget--) { s->failed_pc=0x0c090e84u; return 0; }
r[5]=0x0000000fu;
goto P_0c090e86;
P_0c090e86: /* original d437, guest PC 0x0c090e86 */
if(!s->budget--) { s->failed_pc=0x0c090e86u; return 0; }
r[4]=read(ram,0x0c090f64u,4);
goto P_0c090e88;
P_0c090e88: /* original 6030, guest PC 0x0c090e88 */
if(!s->budget--) { s->failed_pc=0x0c090e88u; return 0; }
tmp=(uint32_t)(int32_t)(int8_t)read(ram,r[3],1);
r[0]=tmp;
goto P_0c090e8a;
P_0c090e8a: /* original 6d43, guest PC 0x0c090e8a */
if(!s->budget--) { s->failed_pc=0x0c090e8au; return 0; }
r[13]=r[4];
goto P_0c090e8c;
P_0c090e8c: /* original 600c, guest PC 0x0c090e8c */
if(!s->budget--) { s->failed_pc=0x0c090e8cu; return 0; }
r[0]=r[0]&255u;
goto P_0c090e8e;
P_0c090e8e: /* original 2509, guest PC 0x0c090e8e */
if(!s->budget--) { s->failed_pc=0x0c090e8eu; return 0; }
r[5]&=r[0];
goto P_0c090e90;
P_0c090e90: /* original 6053, guest PC 0x0c090e90 */
if(!s->budget--) { s->failed_pc=0x0c090e90u; return 0; }
r[0]=r[5];
goto P_0c090e92;
P_0c090e92: /* original 4000, guest PC 0x0c090e92 */
if(!s->budget--) { s->failed_pc=0x0c090e92u; return 0; }
r[17]=(r[17]&~1u)|((r[0]>>31)!=0);
r[0]<<=1;
goto P_0c090e94;
P_0c090e94: /* original 024d, guest PC 0x0c090e94 */
if(!s->budget--) { s->failed_pc=0x0c090e94u; return 0; }
r[2]=(uint32_t)(int32_t)(int16_t)read(ram,r[4]+r[0],2);
goto P_0c090e96;
P_0c090e96: /* original 652d, guest PC 0x0c090e96 */
if(!s->budget--) { s->failed_pc=0x0c090e96u; return 0; }
r[5]=r[2]&65535u;
goto P_0c090e98;
P_0c090e98: /* original d233, guest PC 0x0c090e98 */
if(!s->budget--) { s->failed_pc=0x0c090e98u; return 0; }
r[2]=read(ram,0x0c090f68u,4);
goto P_0c090e9a;
P_0c090e9a: /* original 420b, guest PC 0x0c090e9a */
if(!s->budget--) { s->failed_pc=0x0c090e9au; return 0; }
target=r[2];
r[16]=code_base|0x0c090e9eu;
r[13]-=r[5];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090e9eu) { target=s->pc; goto dispatch; }
goto P_0c090e9e;
P_0c090e9c: /* original 3d58, guest PC 0x0c090e9c */
if(!s->budget--) { s->failed_pc=0x0c090e9cu; return 0; }
r[13]-=r[5];
goto P_0c090e9e;
P_0c090e9e: /* original e306, guest PC 0x0c090e9e */
if(!s->budget--) { s->failed_pc=0x0c090e9eu; return 0; }
r[3]=0x00000006u;
goto P_0c090ea0;
P_0c090ea0: /* original 6403, guest PC 0x0c090ea0 */
if(!s->budget--) { s->failed_pc=0x0c090ea0u; return 0; }
r[4]=r[0];
goto P_0c090ea2;
P_0c090ea2: /* original 2439, guest PC 0x0c090ea2 */
if(!s->budget--) { s->failed_pc=0x0c090ea2u; return 0; }
r[4]&=r[3];
goto P_0c090ea4;
P_0c090ea4: /* original d231, guest PC 0x0c090ea4 */
if(!s->budget--) { s->failed_pc=0x0c090ea4u; return 0; }
r[2]=read(ram,0x0c090f6cu,4);
goto P_0c090ea6;
P_0c090ea6: /* original 34dc, guest PC 0x0c090ea6 */
if(!s->budget--) { s->failed_pc=0x0c090ea6u; return 0; }
r[4]+=r[13];
goto P_0c090ea8;
P_0c090ea8: /* original 6441, guest PC 0x0c090ea8 */
if(!s->budget--) { s->failed_pc=0x0c090ea8u; return 0; }
tmp=(uint32_t)(int32_t)(int16_t)read(ram,r[4],2);
r[4]=tmp;
goto P_0c090eaa;
P_0c090eaa: /* original 644d, guest PC 0x0c090eaa */
if(!s->budget--) { s->failed_pc=0x0c090eaau; return 0; }
r[4]=r[4]&65535u;
goto P_0c090eac;
P_0c090eac: /* original 3d48, guest PC 0x0c090eac */
if(!s->budget--) { s->failed_pc=0x0c090eacu; return 0; }
r[13]-=r[4];
goto P_0c090eae;
P_0c090eae: /* original 65d3, guest PC 0x0c090eae */
if(!s->budget--) { s->failed_pc=0x0c090eaeu; return 0; }
r[5]=r[13];
goto P_0c090eb0;
P_0c090eb0: /* original 420b, guest PC 0x0c090eb0 */
if(!s->budget--) { s->failed_pc=0x0c090eb0u; return 0; }
target=r[2];
r[16]=code_base|0x0c090eb4u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090eb4u) { target=s->pc; goto dispatch; }
goto P_0c090eb4;
P_0c090eb2: /* original 64e3, guest PC 0x0c090eb2 */
if(!s->budget--) { s->failed_pc=0x0c090eb2u; return 0; }
r[4]=r[14];
goto P_0c090eb4;
P_0c090eb4: /* original c72e, guest PC 0x0c090eb4 */
if(!s->budget--) { s->failed_pc=0x0c090eb4u; return 0; }
r[0]=code_base|0x00090f70u;
goto P_0c090eb6;
P_0c090eb6: /* original f908, guest PC 0x0c090eb6 */
if(!s->budget--) { s->failed_pc=0x0c090eb6u; return 0; }
vf3_matrix_load(s,ram,9,r[0]);
goto P_0c090eb8;
P_0c090eb8: /* original e06c, guest PC 0x0c090eb8 */
if(!s->budget--) { s->failed_pc=0x0c090eb8u; return 0; }
r[0]=0x0000006cu;
goto P_0c090eba;
P_0c090eba: /* original fae6, guest PC 0x0c090eba */
if(!s->budget--) { s->failed_pc=0x0c090ebau; return 0; }
vf3_matrix_load(s,ram,10,r[14]+r[0]);
goto P_0c090ebc;
P_0c090ebc: /* original 903f, guest PC 0x0c090ebc */
if(!s->budget--) { s->failed_pc=0x0c090ebcu; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c090f3eu,2);
goto P_0c090ebe;
P_0c090ebe: /* original fbe6, guest PC 0x0c090ebe */
if(!s->budget--) { s->failed_pc=0x0c090ebeu; return 0; }
vf3_matrix_load(s,ram,11,r[14]+r[0]);
goto P_0c090ec0;
P_0c090ec0: /* original 7004, guest PC 0x0c090ec0 */
if(!s->budget--) { s->failed_pc=0x0c090ec0u; return 0; }
r[0]+=0x00000004u;
goto P_0c090ec2;
P_0c090ec2: /* original f6e6, guest PC 0x0c090ec2 */
if(!s->budget--) { s->failed_pc=0x0c090ec2u; return 0; }
vf3_matrix_load(s,ram,6,r[14]+r[0]);
goto P_0c090ec4;
P_0c090ec4: /* original 7004, guest PC 0x0c090ec4 */
if(!s->budget--) { s->failed_pc=0x0c090ec4u; return 0; }
r[0]+=0x00000004u;
goto P_0c090ec6;
P_0c090ec6: /* original f8e6, guest PC 0x0c090ec6 */
if(!s->budget--) { s->failed_pc=0x0c090ec6u; return 0; }
vf3_matrix_load(s,ram,8,r[14]+r[0]);
goto P_0c090ec8;
P_0c090ec8: /* original 7040, guest PC 0x0c090ec8 */
if(!s->budget--) { s->failed_pc=0x0c090ec8u; return 0; }
r[0]+=0x00000040u;
goto P_0c090eca;
P_0c090eca: /* original f4e6, guest PC 0x0c090eca */
if(!s->budget--) { s->failed_pc=0x0c090ecau; return 0; }
vf3_matrix_load(s,ram,4,r[14]+r[0]);
goto P_0c090ecc;
P_0c090ecc: /* original 7004, guest PC 0x0c090ecc */
if(!s->budget--) { s->failed_pc=0x0c090eccu; return 0; }
r[0]+=0x00000004u;
goto P_0c090ece;
P_0c090ece: /* original f7e6, guest PC 0x0c090ece */
if(!s->budget--) { s->failed_pc=0x0c090eceu; return 0; }
vf3_matrix_load(s,ram,7,r[14]+r[0]);
goto P_0c090ed0;
P_0c090ed0: /* original 7004, guest PC 0x0c090ed0 */
if(!s->budget--) { s->failed_pc=0x0c090ed0u; return 0; }
r[0]+=0x00000004u;
goto P_0c090ed2;
P_0c090ed2: /* original f5e6, guest PC 0x0c090ed2 */
if(!s->budget--) { s->failed_pc=0x0c090ed2u; return 0; }
vf3_matrix_load(s,ram,5,r[14]+r[0]);
goto P_0c090ed4;
P_0c090ed4: /* original 9034, guest PC 0x0c090ed4 */
if(!s->budget--) { s->failed_pc=0x0c090ed4u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c090f40u,2);
goto P_0c090ed6;
P_0c090ed6: /* original 04ee, guest PC 0x0c090ed6 */
if(!s->budget--) { s->failed_pc=0x0c090ed6u; return 0; }
r[4]=read(ram,r[14]+r[0],4);
goto P_0c090ed8;
P_0c090ed8: /* original e004, guest PC 0x0c090ed8 */
if(!s->budget--) { s->failed_pc=0x0c090ed8u; return 0; }
r[0]=0x00000004u;
goto P_0c090eda;
P_0c090eda: /* original f49a, guest PC 0x0c090eda */
if(!s->budget--) { s->failed_pc=0x0c090edau; return 0; }
vf3_matrix_store(s,ram,9,r[4]);
goto P_0c090edc;
P_0c090edc: /* original f4a7, guest PC 0x0c090edc */
if(!s->budget--) { s->failed_pc=0x0c090edcu; return 0; }
vf3_matrix_store(s,ram,10,r[4]+r[0]);
goto P_0c090ede;
P_0c090ede: /* original e008, guest PC 0x0c090ede */
if(!s->budget--) { s->failed_pc=0x0c090edeu; return 0; }
r[0]=0x00000008u;
goto P_0c090ee0;
P_0c090ee0: /* original f4b7, guest PC 0x0c090ee0 */
if(!s->budget--) { s->failed_pc=0x0c090ee0u; return 0; }
vf3_matrix_store(s,ram,11,r[4]+r[0]);
goto P_0c090ee2;
P_0c090ee2: /* original e00c, guest PC 0x0c090ee2 */
if(!s->budget--) { s->failed_pc=0x0c090ee2u; return 0; }
r[0]=0x0000000cu;
goto P_0c090ee4;
P_0c090ee4: /* original f467, guest PC 0x0c090ee4 */
if(!s->budget--) { s->failed_pc=0x0c090ee4u; return 0; }
vf3_matrix_store(s,ram,6,r[4]+r[0]);
goto P_0c090ee6;
P_0c090ee6: /* original e010, guest PC 0x0c090ee6 */
if(!s->budget--) { s->failed_pc=0x0c090ee6u; return 0; }
r[0]=0x00000010u;
goto P_0c090ee8;
P_0c090ee8: /* original f487, guest PC 0x0c090ee8 */
if(!s->budget--) { s->failed_pc=0x0c090ee8u; return 0; }
vf3_matrix_store(s,ram,8,r[4]+r[0]);
goto P_0c090eea;
P_0c090eea: /* original e014, guest PC 0x0c090eea */
if(!s->budget--) { s->failed_pc=0x0c090eeau; return 0; }
r[0]=0x00000014u;
goto P_0c090eec;
P_0c090eec: /* original f447, guest PC 0x0c090eec */
if(!s->budget--) { s->failed_pc=0x0c090eecu; return 0; }
vf3_matrix_store(s,ram,4,r[4]+r[0]);
goto P_0c090eee;
P_0c090eee: /* original e018, guest PC 0x0c090eee */
if(!s->budget--) { s->failed_pc=0x0c090eeeu; return 0; }
r[0]=0x00000018u;
goto P_0c090ef0;
P_0c090ef0: /* original f477, guest PC 0x0c090ef0 */
if(!s->budget--) { s->failed_pc=0x0c090ef0u; return 0; }
vf3_matrix_store(s,ram,7,r[4]+r[0]);
goto P_0c090ef2;
P_0c090ef2: /* original e01c, guest PC 0x0c090ef2 */
if(!s->budget--) { s->failed_pc=0x0c090ef2u; return 0; }
r[0]=0x0000001cu;
goto P_0c090ef4;
P_0c090ef4: /* original f457, guest PC 0x0c090ef4 */
if(!s->budget--) { s->failed_pc=0x0c090ef4u; return 0; }
vf3_matrix_store(s,ram,5,r[4]+r[0]);
goto P_0c090ef6;
P_0c090ef6: /* original d31f, guest PC 0x0c090ef6 */
if(!s->budget--) { s->failed_pc=0x0c090ef6u; return 0; }
r[3]=read(ram,0x0c090f74u,4);
goto P_0c090ef8;
P_0c090ef8: /* original 430b, guest PC 0x0c090ef8 */
if(!s->budget--) { s->failed_pc=0x0c090ef8u; return 0; }
target=r[3];
r[16]=code_base|0x0c090efcu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090efcu) { target=s->pc; goto dispatch; }
goto P_0c090efc;
P_0c090efa: /* original 64e3, guest PC 0x0c090efa */
if(!s->budget--) { s->failed_pc=0x0c090efau; return 0; }
r[4]=r[14];
goto P_0c090efc;
P_0c090efc: /* original 4f26, guest PC 0x0c090efc */
if(!s->budget--) { s->failed_pc=0x0c090efcu; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c090efe;
P_0c090efe: /* original 9020, guest PC 0x0c090efe */
if(!s->budget--) { s->failed_pc=0x0c090efeu; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c090f42u,2);
goto P_0c090f00;
P_0c090f00: /* original e201, guest PC 0x0c090f00 */
if(!s->budget--) { s->failed_pc=0x0c090f00u; return 0; }
r[2]=0x00000001u;
goto P_0c090f02;
P_0c090f02: /* original 0e24, guest PC 0x0c090f02 */
if(!s->budget--) { s->failed_pc=0x0c090f02u; return 0; }
write(ram,r[14]+r[0],r[2],1);
goto P_0c090f04;
P_0c090f04: /* original 6df6, guest PC 0x0c090f04 */
if(!s->budget--) { s->failed_pc=0x0c090f04u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[13]=tmp;
goto P_0c090f06;
P_0c090f06: /* original 000b, guest PC 0x0c090f06 */
if(!s->budget--) { s->failed_pc=0x0c090f06u; return 0; }
target=r[16];
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
s->pc=target; return ram->oob==0;
P_0c090f08: /* original 6ef6, guest PC 0x0c090f08 */
if(!s->budget--) { s->failed_pc=0x0c090f08u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c090f0a;
P_0c090f0a: /* original 2fe6, guest PC 0x0c090f0a */
if(!s->budget--) { s->failed_pc=0x0c090f0au; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c090f0c;
P_0c090f0c: /* original d11b, guest PC 0x0c090f0c */
if(!s->budget--) { s->failed_pc=0x0c090f0cu; return 0; }
r[1]=read(ram,0x0c090f7cu,4);
goto P_0c090f0e;
P_0c090f0e: /* original 4f22, guest PC 0x0c090f0e */
if(!s->budget--) { s->failed_pc=0x0c090f0eu; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c090f10;
P_0c090f10: /* original 6212, guest PC 0x0c090f10 */
if(!s->budget--) { s->failed_pc=0x0c090f10u; return 0; }
tmp=read(ram,r[1],4);
r[2]=tmp;
goto P_0c090f12;
P_0c090f12: /* original d319, guest PC 0x0c090f12 */
if(!s->budget--) { s->failed_pc=0x0c090f12u; return 0; }
r[3]=read(ram,0x0c090f78u,4);
goto P_0c090f14;
P_0c090f14: /* original 2238, guest PC 0x0c090f14 */
if(!s->budget--) { s->failed_pc=0x0c090f14u; return 0; }
r[17]=(r[17]&~1u)|(((r[2]&r[3])==0)!=0);
goto P_0c090f16;
P_0c090f16: /* original 8f0f, guest PC 0x0c090f16 */
if(!s->budget--) { s->failed_pc=0x0c090f16u; return 0; }
cond=r[17]&1u;
r[14]=r[4];
if(!cond) { goto P_0c090f38; }
goto P_0c090f1a;
P_0c090f18: /* original 6e43, guest PC 0x0c090f18 */
if(!s->budget--) { s->failed_pc=0x0c090f18u; return 0; }
r[14]=r[4];
goto P_0c090f1a;
P_0c090f1a: /* original d30c, guest PC 0x0c090f1a */
if(!s->budget--) { s->failed_pc=0x0c090f1au; return 0; }
r[3]=read(ram,0x0c090f4cu,4);
goto P_0c090f1c;
P_0c090f1c: /* original 430b, guest PC 0x0c090f1c */
if(!s->budget--) { s->failed_pc=0x0c090f1cu; return 0; }
target=r[3];
r[16]=code_base|0x0c090f20u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090f20u) { target=s->pc; goto dispatch; }
goto P_0c090f20;
P_0c090f1e: /* original 64e3, guest PC 0x0c090f1e */
if(!s->budget--) { s->failed_pc=0x0c090f1eu; return 0; }
r[4]=r[14];
goto P_0c090f20;
P_0c090f20: /* original d20b, guest PC 0x0c090f20 */
if(!s->budget--) { s->failed_pc=0x0c090f20u; return 0; }
r[2]=read(ram,0x0c090f50u,4);
goto P_0c090f22;
P_0c090f22: /* original 420b, guest PC 0x0c090f22 */
if(!s->budget--) { s->failed_pc=0x0c090f22u; return 0; }
target=r[2];
r[16]=code_base|0x0c090f26u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090f26u) { target=s->pc; goto dispatch; }
goto P_0c090f26;
P_0c090f24: /* original 64e3, guest PC 0x0c090f24 */
if(!s->budget--) { s->failed_pc=0x0c090f24u; return 0; }
r[4]=r[14];
goto P_0c090f26;
P_0c090f26: /* original d316, guest PC 0x0c090f26 */
if(!s->budget--) { s->failed_pc=0x0c090f26u; return 0; }
r[3]=read(ram,0x0c090f80u,4);
goto P_0c090f28;
P_0c090f28: /* original 430b, guest PC 0x0c090f28 */
if(!s->budget--) { s->failed_pc=0x0c090f28u; return 0; }
target=r[3];
r[16]=code_base|0x0c090f2cu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090f2cu) { target=s->pc; goto dispatch; }
goto P_0c090f2c;
P_0c090f2a: /* original 64e3, guest PC 0x0c090f2a */
if(!s->budget--) { s->failed_pc=0x0c090f2au; return 0; }
r[4]=r[14];
goto P_0c090f2c;
P_0c090f2c: /* original d20a, guest PC 0x0c090f2c */
if(!s->budget--) { s->failed_pc=0x0c090f2cu; return 0; }
r[2]=read(ram,0x0c090f58u,4);
goto P_0c090f2e;
P_0c090f2e: /* original 420b, guest PC 0x0c090f2e */
if(!s->budget--) { s->failed_pc=0x0c090f2eu; return 0; }
target=r[2];
r[16]=code_base|0x0c090f32u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090f32u) { target=s->pc; goto dispatch; }
goto P_0c090f32;
P_0c090f30: /* original 64e3, guest PC 0x0c090f30 */
if(!s->budget--) { s->failed_pc=0x0c090f30u; return 0; }
r[4]=r[14];
goto P_0c090f32;
P_0c090f32: /* original d30a, guest PC 0x0c090f32 */
if(!s->budget--) { s->failed_pc=0x0c090f32u; return 0; }
r[3]=read(ram,0x0c090f5cu,4);
goto P_0c090f34;
P_0c090f34: /* original 430b, guest PC 0x0c090f34 */
if(!s->budget--) { s->failed_pc=0x0c090f34u; return 0; }
target=r[3];
r[16]=code_base|0x0c090f38u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c090f38u) { target=s->pc; goto dispatch; }
goto P_0c090f38;
P_0c090f36: /* original 64e3, guest PC 0x0c090f36 */
if(!s->budget--) { s->failed_pc=0x0c090f36u; return 0; }
r[4]=r[14];
goto P_0c090f38;
P_0c090f38: /* original 4f26, guest PC 0x0c090f38 */
if(!s->budget--) { s->failed_pc=0x0c090f38u; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c090f3a;
P_0c090f3a: /* original 000b, guest PC 0x0c090f3a */
if(!s->budget--) { s->failed_pc=0x0c090f3au; return 0; }
target=r[16];
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
s->pc=target; return ram->oob==0;
P_0c090f3c: /* original 6ef6, guest PC 0x0c090f3c */
if(!s->budget--) { s->failed_pc=0x0c090f3cu; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
if(!vf3_matrix_family(0x0c090f3eu,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c090f3eu; return 0; } return 1;
P_0c0910bc: /* original 2fe6, guest PC 0x0c0910bc */
if(!s->budget--) { s->failed_pc=0x0c0910bcu; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c0910be;
P_0c0910be: /* original 4f22, guest PC 0x0c0910be */
if(!s->budget--) { s->failed_pc=0x0c0910beu; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c0910c0;
P_0c0910c0: /* original d33f, guest PC 0x0c0910c0 */
if(!s->budget--) { s->failed_pc=0x0c0910c0u; return 0; }
r[3]=read(ram,0x0c0911c0u,4);
goto P_0c0910c2;
P_0c0910c2: /* original 7ffc, guest PC 0x0c0910c2 */
if(!s->budget--) { s->failed_pc=0x0c0910c2u; return 0; }
r[15]+=0xfffffffcu;
goto P_0c0910c4;
P_0c0910c4: /* original 430b, guest PC 0x0c0910c4 */
if(!s->budget--) { s->failed_pc=0x0c0910c4u; return 0; }
target=r[3];
r[16]=code_base|0x0c0910c8u;
r[14]=r[4];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0910c8u) { target=s->pc; goto dispatch; }
goto P_0c0910c8;
P_0c0910c6: /* original 6e43, guest PC 0x0c0910c6 */
if(!s->budget--) { s->failed_pc=0x0c0910c6u; return 0; }
r[14]=r[4];
goto P_0c0910c8;
P_0c0910c8: /* original 54ec, guest PC 0x0c0910c8 */
if(!s->budget--) { s->failed_pc=0x0c0910c8u; return 0; }
r[4]=read(ram,r[14]+48,4);
goto P_0c0910ca;
P_0c0910ca: /* original e240, guest PC 0x0c0910ca */
if(!s->budget--) { s->failed_pc=0x0c0910cau; return 0; }
r[2]=0x00000040u;
goto P_0c0910cc;
P_0c0910cc: /* original 6723, guest PC 0x0c0910cc */
if(!s->budget--) { s->failed_pc=0x0c0910ccu; return 0; }
r[7]=r[2];
goto P_0c0910ce;
P_0c0910ce: /* original 242b, guest PC 0x0c0910ce */
if(!s->budget--) { s->failed_pc=0x0c0910ceu; return 0; }
r[4]|=r[2];
goto P_0c0910d0;
P_0c0910d0: /* original 1e4c, guest PC 0x0c0910d0 */
if(!s->budget--) { s->failed_pc=0x0c0910d0u; return 0; }
write(ram,r[14]+48,r[4],4);
goto P_0c0910d2;
P_0c0910d2: /* original 9071, guest PC 0x0c0910d2 */
if(!s->budget--) { s->failed_pc=0x0c0910d2u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0911b8u,2);
goto P_0c0910d4;
P_0c0910d4: /* original d33b, guest PC 0x0c0910d4 */
if(!s->budget--) { s->failed_pc=0x0c0910d4u; return 0; }
r[3]=read(ram,0x0c0911c4u,4);
goto P_0c0910d6;
P_0c0910d6: /* original 04ee, guest PC 0x0c0910d6 */
if(!s->budget--) { s->failed_pc=0x0c0910d6u; return 0; }
r[4]=read(ram,r[14]+r[0],4);
goto P_0c0910d8;
P_0c0910d8: /* original d03b, guest PC 0x0c0910d8 */
if(!s->budget--) { s->failed_pc=0x0c0910d8u; return 0; }
r[0]=read(ram,0x0c0911c8u,4);
goto P_0c0910da;
P_0c0910da: /* original 4409, guest PC 0x0c0910da */
if(!s->budget--) { s->failed_pc=0x0c0910dau; return 0; }
r[4]>>=2;
goto P_0c0910dc;
P_0c0910dc: /* original 6532, guest PC 0x0c0910dc */
if(!s->budget--) { s->failed_pc=0x0c0910dcu; return 0; }
tmp=read(ram,r[3],4);
r[5]=tmp;
goto P_0c0910de;
P_0c0910de: /* original 4408, guest PC 0x0c0910de */
if(!s->budget--) { s->failed_pc=0x0c0910deu; return 0; }
r[4]<<=2;
goto P_0c0910e0;
P_0c0910e0: /* original 044e, guest PC 0x0c0910e0 */
if(!s->budget--) { s->failed_pc=0x0c0910e0u; return 0; }
r[4]=read(ram,r[4]+r[0],4);
goto P_0c0910e2;
P_0c0910e2: /* original e061, guest PC 0x0c0910e2 */
if(!s->budget--) { s->failed_pc=0x0c0910e2u; return 0; }
r[0]=0x00000061u;
goto P_0c0910e4;
P_0c0910e4: /* original 005c, guest PC 0x0c0910e4 */
if(!s->budget--) { s->failed_pc=0x0c0910e4u; return 0; }
r[0]=(uint32_t)(int32_t)(int8_t)read(ram,r[5]+r[0],1);
goto P_0c0910e6;
P_0c0910e6: /* original 600c, guest PC 0x0c0910e6 */
if(!s->budget--) { s->failed_pc=0x0c0910e6u; return 0; }
r[0]=r[0]&255u;
goto P_0c0910e8;
P_0c0910e8: /* original 4000, guest PC 0x0c0910e8 */
if(!s->budget--) { s->failed_pc=0x0c0910e8u; return 0; }
r[17]=(r[17]&~1u)|((r[0]>>31)!=0);
r[0]<<=1;
goto P_0c0910ea;
P_0c0910ea: /* original 064d, guest PC 0x0c0910ea */
if(!s->budget--) { s->failed_pc=0x0c0910eau; return 0; }
r[6]=(uint32_t)(int32_t)(int16_t)read(ram,r[4]+r[0],2);
goto P_0c0910ec;
P_0c0910ec: /* original 666d, guest PC 0x0c0910ec */
if(!s->budget--) { s->failed_pc=0x0c0910ecu; return 0; }
r[6]=r[6]&65535u;
goto P_0c0910ee;
P_0c0910ee: /* original 3468, guest PC 0x0c0910ee */
if(!s->budget--) { s->failed_pc=0x0c0910eeu; return 0; }
r[4]-=r[6];
goto P_0c0910f0;
P_0c0910f0: /* original 6643, guest PC 0x0c0910f0 */
if(!s->budget--) { s->failed_pc=0x0c0910f0u; return 0; }
r[6]=r[4];
goto P_0c0910f2;
P_0c0910f2: /* original 2f42, guest PC 0x0c0910f2 */
if(!s->budget--) { s->failed_pc=0x0c0910f2u; return 0; }
write(ram,r[15],r[4],4);
goto P_0c0910f4;
P_0c0910f4: /* original bcd4, guest PC 0x0c0910f4 */
if(!s->budget--) { s->failed_pc=0x0c0910f4u; return 0; }
target=code_base|0x0c090aa0u; r[16]=code_base|0x0c0910f8u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0910f8u) { target=s->pc; goto dispatch; }
goto P_0c0910f8;
P_0c0910f6: /* original 64e3, guest PC 0x0c0910f6 */
if(!s->budget--) { s->failed_pc=0x0c0910f6u; return 0; }
r[4]=r[14];
goto P_0c0910f8;
P_0c0910f8: /* original 7f04, guest PC 0x0c0910f8 */
if(!s->budget--) { s->failed_pc=0x0c0910f8u; return 0; }
r[15]+=0x00000004u;
goto P_0c0910fa;
P_0c0910fa: /* original 905e, guest PC 0x0c0910fa */
if(!s->budget--) { s->failed_pc=0x0c0910fau; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0911bau,2);
goto P_0c0910fc;
P_0c0910fc: /* original 4f26, guest PC 0x0c0910fc */
if(!s->budget--) { s->failed_pc=0x0c0910fcu; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c0910fe;
P_0c0910fe: /* original e309, guest PC 0x0c0910fe */
if(!s->budget--) { s->failed_pc=0x0c0910feu; return 0; }
r[3]=0x00000009u;
goto P_0c091100;
P_0c091100: /* original 64e3, guest PC 0x0c091100 */
if(!s->budget--) { s->failed_pc=0x0c091100u; return 0; }
r[4]=r[14];
goto P_0c091102;
P_0c091102: /* original 0e34, guest PC 0x0c091102 */
if(!s->budget--) { s->failed_pc=0x0c091102u; return 0; }
write(ram,r[14]+r[0],r[3],1);
goto P_0c091104;
P_0c091104: /* original a000, guest PC 0x0c091104 */
if(!s->budget--) { s->failed_pc=0x0c091104u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c091108;
P_0c091106: /* original 6ef6, guest PC 0x0c091106 */
if(!s->budget--) { s->failed_pc=0x0c091106u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c091108;
P_0c091108: /* original 2fe6, guest PC 0x0c091108 */
if(!s->budget--) { s->failed_pc=0x0c091108u; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c09110a;
P_0c09110a: /* original d131, guest PC 0x0c09110a */
if(!s->budget--) { s->failed_pc=0x0c09110au; return 0; }
r[1]=read(ram,0x0c0911d0u,4);
goto P_0c09110c;
P_0c09110c: /* original 4f22, guest PC 0x0c09110c */
if(!s->budget--) { s->failed_pc=0x0c09110cu; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c09110e;
P_0c09110e: /* original 6212, guest PC 0x0c09110e */
if(!s->budget--) { s->failed_pc=0x0c09110eu; return 0; }
tmp=read(ram,r[1],4);
r[2]=tmp;
goto P_0c091110;
P_0c091110: /* original d32e, guest PC 0x0c091110 */
if(!s->budget--) { s->failed_pc=0x0c091110u; return 0; }
r[3]=read(ram,0x0c0911ccu,4);
goto P_0c091112;
P_0c091112: /* original 2238, guest PC 0x0c091112 */
if(!s->budget--) { s->failed_pc=0x0c091112u; return 0; }
r[17]=(r[17]&~1u)|(((r[2]&r[3])==0)!=0);
goto P_0c091114;
P_0c091114: /* original 8f11, guest PC 0x0c091114 */
if(!s->budget--) { s->failed_pc=0x0c091114u; return 0; }
cond=r[17]&1u;
r[14]=r[4];
if(!cond) { goto P_0c09113a; }
goto P_0c091118;
P_0c091116: /* original 6e43, guest PC 0x0c091116 */
if(!s->budget--) { s->failed_pc=0x0c091116u; return 0; }
r[14]=r[4];
goto P_0c091118;
P_0c091118: /* original d32e, guest PC 0x0c091118 */
if(!s->budget--) { s->failed_pc=0x0c091118u; return 0; }
r[3]=read(ram,0x0c0911d4u,4);
goto P_0c09111a;
P_0c09111a: /* original 430b, guest PC 0x0c09111a */
if(!s->budget--) { s->failed_pc=0x0c09111au; return 0; }
target=r[3];
r[16]=code_base|0x0c09111eu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c09111eu) { target=s->pc; goto dispatch; }
goto P_0c09111e;
P_0c09111c: /* original 64e3, guest PC 0x0c09111c */
if(!s->budget--) { s->failed_pc=0x0c09111cu; return 0; }
r[4]=r[14];
goto P_0c09111e;
P_0c09111e: /* original d22e, guest PC 0x0c09111e */
if(!s->budget--) { s->failed_pc=0x0c09111eu; return 0; }
r[2]=read(ram,0x0c0911d8u,4);
goto P_0c091120;
P_0c091120: /* original 420b, guest PC 0x0c091120 */
if(!s->budget--) { s->failed_pc=0x0c091120u; return 0; }
target=r[2];
r[16]=code_base|0x0c091124u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091124u) { target=s->pc; goto dispatch; }
goto P_0c091124;
P_0c091122: /* original 64e3, guest PC 0x0c091122 */
if(!s->budget--) { s->failed_pc=0x0c091122u; return 0; }
r[4]=r[14];
goto P_0c091124;
P_0c091124: /* original d32d, guest PC 0x0c091124 */
if(!s->budget--) { s->failed_pc=0x0c091124u; return 0; }
r[3]=read(ram,0x0c0911dcu,4);
goto P_0c091126;
P_0c091126: /* original 430b, guest PC 0x0c091126 */
if(!s->budget--) { s->failed_pc=0x0c091126u; return 0; }
target=r[3];
r[16]=code_base|0x0c09112au;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c09112au) { target=s->pc; goto dispatch; }
goto P_0c09112a;
P_0c091128: /* original 64e3, guest PC 0x0c091128 */
if(!s->budget--) { s->failed_pc=0x0c091128u; return 0; }
r[4]=r[14];
goto P_0c09112a;
P_0c09112a: /* original bb59, guest PC 0x0c09112a */
if(!s->budget--) { s->failed_pc=0x0c09112au; return 0; }
target=code_base|0x0c0907e0u; r[16]=code_base|0x0c09112eu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c09112eu) { target=s->pc; goto dispatch; }
goto P_0c09112e;
P_0c09112c: /* original 64e3, guest PC 0x0c09112c */
if(!s->budget--) { s->failed_pc=0x0c09112cu; return 0; }
r[4]=r[14];
goto P_0c09112e;
P_0c09112e: /* original d32c, guest PC 0x0c09112e */
if(!s->budget--) { s->failed_pc=0x0c09112eu; return 0; }
r[3]=read(ram,0x0c0911e0u,4);
goto P_0c091130;
P_0c091130: /* original 430b, guest PC 0x0c091130 */
if(!s->budget--) { s->failed_pc=0x0c091130u; return 0; }
target=r[3];
r[16]=code_base|0x0c091134u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091134u) { target=s->pc; goto dispatch; }
goto P_0c091134;
P_0c091132: /* original 64e3, guest PC 0x0c091132 */
if(!s->budget--) { s->failed_pc=0x0c091132u; return 0; }
r[4]=r[14];
goto P_0c091134;
P_0c091134: /* original d22b, guest PC 0x0c091134 */
if(!s->budget--) { s->failed_pc=0x0c091134u; return 0; }
r[2]=read(ram,0x0c0911e4u,4);
goto P_0c091136;
P_0c091136: /* original 420b, guest PC 0x0c091136 */
if(!s->budget--) { s->failed_pc=0x0c091136u; return 0; }
target=r[2];
r[16]=code_base|0x0c09113au;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c09113au) { target=s->pc; goto dispatch; }
goto P_0c09113a;
P_0c091138: /* original 64e3, guest PC 0x0c091138 */
if(!s->budget--) { s->failed_pc=0x0c091138u; return 0; }
r[4]=r[14];
goto P_0c09113a;
P_0c09113a: /* original 4f26, guest PC 0x0c09113a */
if(!s->budget--) { s->failed_pc=0x0c09113au; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c09113c;
P_0c09113c: /* original 000b, guest PC 0x0c09113c */
if(!s->budget--) { s->failed_pc=0x0c09113cu; return 0; }
target=r[16];
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
s->pc=target; return ram->oob==0;
P_0c09113e: /* original 6ef6, guest PC 0x0c09113e */
if(!s->budget--) { s->failed_pc=0x0c09113eu; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c091140;
P_0c091140: /* original 2fe6, guest PC 0x0c091140 */
if(!s->budget--) { s->failed_pc=0x0c091140u; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c091142;
P_0c091142: /* original 4f22, guest PC 0x0c091142 */
if(!s->budget--) { s->failed_pc=0x0c091142u; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c091144;
P_0c091144: /* original d31e, guest PC 0x0c091144 */
if(!s->budget--) { s->failed_pc=0x0c091144u; return 0; }
r[3]=read(ram,0x0c0911c0u,4);
goto P_0c091146;
P_0c091146: /* original 7ffc, guest PC 0x0c091146 */
if(!s->budget--) { s->failed_pc=0x0c091146u; return 0; }
r[15]+=0xfffffffcu;
goto P_0c091148;
P_0c091148: /* original 430b, guest PC 0x0c091148 */
if(!s->budget--) { s->failed_pc=0x0c091148u; return 0; }
target=r[3];
r[16]=code_base|0x0c09114cu;
r[14]=r[4];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c09114cu) { target=s->pc; goto dispatch; }
goto P_0c09114c;
P_0c09114a: /* original 6e43, guest PC 0x0c09114a */
if(!s->budget--) { s->failed_pc=0x0c09114au; return 0; }
r[14]=r[4];
goto P_0c09114c;
P_0c09114c: /* original e061, guest PC 0x0c09114c */
if(!s->budget--) { s->failed_pc=0x0c09114cu; return 0; }
r[0]=0x00000061u;
goto P_0c09114e;
P_0c09114e: /* original 9235, guest PC 0x0c09114e */
if(!s->budget--) { s->failed_pc=0x0c09114eu; return 0; }
r[2]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0911bcu,2);
goto P_0c091150;
P_0c091150: /* original 54ec, guest PC 0x0c091150 */
if(!s->budget--) { s->failed_pc=0x0c091150u; return 0; }
r[4]=read(ram,r[14]+48,4);
goto P_0c091152;
P_0c091152: /* original 6723, guest PC 0x0c091152 */
if(!s->budget--) { s->failed_pc=0x0c091152u; return 0; }
r[7]=r[2];
goto P_0c091154;
P_0c091154: /* original 242b, guest PC 0x0c091154 */
if(!s->budget--) { s->failed_pc=0x0c091154u; return 0; }
r[4]|=r[2];
goto P_0c091156;
P_0c091156: /* original 1e4c, guest PC 0x0c091156 */
if(!s->budget--) { s->failed_pc=0x0c091156u; return 0; }
write(ram,r[14]+48,r[4],4);
goto P_0c091158;
P_0c091158: /* original d323, guest PC 0x0c091158 */
if(!s->budget--) { s->failed_pc=0x0c091158u; return 0; }
r[3]=read(ram,0x0c0911e8u,4);
goto P_0c09115a;
P_0c09115a: /* original d624, guest PC 0x0c09115a */
if(!s->budget--) { s->failed_pc=0x0c09115au; return 0; }
r[6]=read(ram,0x0c0911ecu,4);
goto P_0c09115c;
P_0c09115c: /* original 6532, guest PC 0x0c09115c */
if(!s->budget--) { s->failed_pc=0x0c09115cu; return 0; }
tmp=read(ram,r[3],4);
r[5]=tmp;
goto P_0c09115e;
P_0c09115e: /* original 005c, guest PC 0x0c09115e */
if(!s->budget--) { s->failed_pc=0x0c09115eu; return 0; }
r[0]=(uint32_t)(int32_t)(int8_t)read(ram,r[5]+r[0],1);
goto P_0c091160;
P_0c091160: /* original 600c, guest PC 0x0c091160 */
if(!s->budget--) { s->failed_pc=0x0c091160u; return 0; }
r[0]=r[0]&255u;
goto P_0c091162;
P_0c091162: /* original 4000, guest PC 0x0c091162 */
if(!s->budget--) { s->failed_pc=0x0c091162u; return 0; }
r[17]=(r[17]&~1u)|((r[0]>>31)!=0);
r[0]<<=1;
goto P_0c091164;
P_0c091164: /* original 046d, guest PC 0x0c091164 */
if(!s->budget--) { s->failed_pc=0x0c091164u; return 0; }
r[4]=(uint32_t)(int32_t)(int16_t)read(ram,r[6]+r[0],2);
goto P_0c091166;
P_0c091166: /* original 644d, guest PC 0x0c091166 */
if(!s->budget--) { s->failed_pc=0x0c091166u; return 0; }
r[4]=r[4]&65535u;
goto P_0c091168;
P_0c091168: /* original 3648, guest PC 0x0c091168 */
if(!s->budget--) { s->failed_pc=0x0c091168u; return 0; }
r[6]-=r[4];
goto P_0c09116a;
P_0c09116a: /* original 2f62, guest PC 0x0c09116a */
if(!s->budget--) { s->failed_pc=0x0c09116au; return 0; }
write(ram,r[15],r[6],4);
goto P_0c09116c;
P_0c09116c: /* original bc98, guest PC 0x0c09116c */
if(!s->budget--) { s->failed_pc=0x0c09116cu; return 0; }
target=code_base|0x0c090aa0u; r[16]=code_base|0x0c091170u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091170u) { target=s->pc; goto dispatch; }
goto P_0c091170;
P_0c09116e: /* original 64e3, guest PC 0x0c09116e */
if(!s->budget--) { s->failed_pc=0x0c09116eu; return 0; }
r[4]=r[14];
goto P_0c091170;
P_0c091170: /* original 7f04, guest PC 0x0c091170 */
if(!s->budget--) { s->failed_pc=0x0c091170u; return 0; }
r[15]+=0x00000004u;
goto P_0c091172;
P_0c091172: /* original 9022, guest PC 0x0c091172 */
if(!s->budget--) { s->failed_pc=0x0c091172u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0911bau,2);
goto P_0c091174;
P_0c091174: /* original 4f26, guest PC 0x0c091174 */
if(!s->budget--) { s->failed_pc=0x0c091174u; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c091176;
P_0c091176: /* original e30b, guest PC 0x0c091176 */
if(!s->budget--) { s->failed_pc=0x0c091176u; return 0; }
r[3]=0x0000000bu;
goto P_0c091178;
P_0c091178: /* original 64e3, guest PC 0x0c091178 */
if(!s->budget--) { s->failed_pc=0x0c091178u; return 0; }
r[4]=r[14];
goto P_0c09117a;
P_0c09117a: /* original 0e34, guest PC 0x0c09117a */
if(!s->budget--) { s->failed_pc=0x0c09117au; return 0; }
write(ram,r[14]+r[0],r[3],1);
goto P_0c09117c;
P_0c09117c: /* original a000, guest PC 0x0c09117c */
if(!s->budget--) { s->failed_pc=0x0c09117cu; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c091180;
P_0c09117e: /* original 6ef6, guest PC 0x0c09117e */
if(!s->budget--) { s->failed_pc=0x0c09117eu; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c091180;
P_0c091180: /* original 2fe6, guest PC 0x0c091180 */
if(!s->budget--) { s->failed_pc=0x0c091180u; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c091182;
P_0c091182: /* original d113, guest PC 0x0c091182 */
if(!s->budget--) { s->failed_pc=0x0c091182u; return 0; }
r[1]=read(ram,0x0c0911d0u,4);
goto P_0c091184;
P_0c091184: /* original 4f22, guest PC 0x0c091184 */
if(!s->budget--) { s->failed_pc=0x0c091184u; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c091186;
P_0c091186: /* original 6212, guest PC 0x0c091186 */
if(!s->budget--) { s->failed_pc=0x0c091186u; return 0; }
tmp=read(ram,r[1],4);
r[2]=tmp;
goto P_0c091188;
P_0c091188: /* original d310, guest PC 0x0c091188 */
if(!s->budget--) { s->failed_pc=0x0c091188u; return 0; }
r[3]=read(ram,0x0c0911ccu,4);
goto P_0c09118a;
P_0c09118a: /* original 2238, guest PC 0x0c09118a */
if(!s->budget--) { s->failed_pc=0x0c09118au; return 0; }
r[17]=(r[17]&~1u)|(((r[2]&r[3])==0)!=0);
goto P_0c09118c;
P_0c09118c: /* original 8f11, guest PC 0x0c09118c */
if(!s->budget--) { s->failed_pc=0x0c09118cu; return 0; }
cond=r[17]&1u;
r[14]=r[4];
if(!cond) { goto P_0c0911b2; }
goto P_0c091190;
P_0c09118e: /* original 6e43, guest PC 0x0c09118e */
if(!s->budget--) { s->failed_pc=0x0c09118eu; return 0; }
r[14]=r[4];
goto P_0c091190;
P_0c091190: /* original d310, guest PC 0x0c091190 */
if(!s->budget--) { s->failed_pc=0x0c091190u; return 0; }
r[3]=read(ram,0x0c0911d4u,4);
goto P_0c091192;
P_0c091192: /* original 430b, guest PC 0x0c091192 */
if(!s->budget--) { s->failed_pc=0x0c091192u; return 0; }
target=r[3];
r[16]=code_base|0x0c091196u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091196u) { target=s->pc; goto dispatch; }
goto P_0c091196;
P_0c091194: /* original 64e3, guest PC 0x0c091194 */
if(!s->budget--) { s->failed_pc=0x0c091194u; return 0; }
r[4]=r[14];
goto P_0c091196;
P_0c091196: /* original d210, guest PC 0x0c091196 */
if(!s->budget--) { s->failed_pc=0x0c091196u; return 0; }
r[2]=read(ram,0x0c0911d8u,4);
goto P_0c091198;
P_0c091198: /* original 420b, guest PC 0x0c091198 */
if(!s->budget--) { s->failed_pc=0x0c091198u; return 0; }
target=r[2];
r[16]=code_base|0x0c09119cu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c09119cu) { target=s->pc; goto dispatch; }
goto P_0c09119c;
P_0c09119a: /* original 64e3, guest PC 0x0c09119a */
if(!s->budget--) { s->failed_pc=0x0c09119au; return 0; }
r[4]=r[14];
goto P_0c09119c;
P_0c09119c: /* original d30f, guest PC 0x0c09119c */
if(!s->budget--) { s->failed_pc=0x0c09119cu; return 0; }
r[3]=read(ram,0x0c0911dcu,4);
goto P_0c09119e;
P_0c09119e: /* original 430b, guest PC 0x0c09119e */
if(!s->budget--) { s->failed_pc=0x0c09119eu; return 0; }
target=r[3];
r[16]=code_base|0x0c0911a2u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0911a2u) { target=s->pc; goto dispatch; }
goto P_0c0911a2;
P_0c0911a0: /* original 64e3, guest PC 0x0c0911a0 */
if(!s->budget--) { s->failed_pc=0x0c0911a0u; return 0; }
r[4]=r[14];
goto P_0c0911a2;
P_0c0911a2: /* original bb1d, guest PC 0x0c0911a2 */
if(!s->budget--) { s->failed_pc=0x0c0911a2u; return 0; }
target=code_base|0x0c0907e0u; r[16]=code_base|0x0c0911a6u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0911a6u) { target=s->pc; goto dispatch; }
goto P_0c0911a6;
P_0c0911a4: /* original 64e3, guest PC 0x0c0911a4 */
if(!s->budget--) { s->failed_pc=0x0c0911a4u; return 0; }
r[4]=r[14];
goto P_0c0911a6;
P_0c0911a6: /* original d30e, guest PC 0x0c0911a6 */
if(!s->budget--) { s->failed_pc=0x0c0911a6u; return 0; }
r[3]=read(ram,0x0c0911e0u,4);
goto P_0c0911a8;
P_0c0911a8: /* original 430b, guest PC 0x0c0911a8 */
if(!s->budget--) { s->failed_pc=0x0c0911a8u; return 0; }
target=r[3];
r[16]=code_base|0x0c0911acu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0911acu) { target=s->pc; goto dispatch; }
goto P_0c0911ac;
P_0c0911aa: /* original 64e3, guest PC 0x0c0911aa */
if(!s->budget--) { s->failed_pc=0x0c0911aau; return 0; }
r[4]=r[14];
goto P_0c0911ac;
P_0c0911ac: /* original d20d, guest PC 0x0c0911ac */
if(!s->budget--) { s->failed_pc=0x0c0911acu; return 0; }
r[2]=read(ram,0x0c0911e4u,4);
goto P_0c0911ae;
P_0c0911ae: /* original 420b, guest PC 0x0c0911ae */
if(!s->budget--) { s->failed_pc=0x0c0911aeu; return 0; }
target=r[2];
r[16]=code_base|0x0c0911b2u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0911b2u) { target=s->pc; goto dispatch; }
goto P_0c0911b2;
P_0c0911b0: /* original 64e3, guest PC 0x0c0911b0 */
if(!s->budget--) { s->failed_pc=0x0c0911b0u; return 0; }
r[4]=r[14];
goto P_0c0911b2;
P_0c0911b2: /* original 4f26, guest PC 0x0c0911b2 */
if(!s->budget--) { s->failed_pc=0x0c0911b2u; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c0911b4;
P_0c0911b4: /* original 000b, guest PC 0x0c0911b4 */
if(!s->budget--) { s->failed_pc=0x0c0911b4u; return 0; }
target=r[16];
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
s->pc=target; return ram->oob==0;
P_0c0911b6: /* original 6ef6, guest PC 0x0c0911b6 */
if(!s->budget--) { s->failed_pc=0x0c0911b6u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
if(!vf3_matrix_family(0x0c0911b8u,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c0911b8u; return 0; } return 1;
P_0c0911f0: /* original 2fe6, guest PC 0x0c0911f0 */
if(!s->budget--) { s->failed_pc=0x0c0911f0u; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c0911f2;
P_0c0911f2: /* original 4f22, guest PC 0x0c0911f2 */
if(!s->budget--) { s->failed_pc=0x0c0911f2u; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c0911f4;
P_0c0911f4: /* original d33d, guest PC 0x0c0911f4 */
if(!s->budget--) { s->failed_pc=0x0c0911f4u; return 0; }
r[3]=read(ram,0x0c0912ecu,4);
goto P_0c0911f6;
P_0c0911f6: /* original 430b, guest PC 0x0c0911f6 */
if(!s->budget--) { s->failed_pc=0x0c0911f6u; return 0; }
target=r[3];
r[16]=code_base|0x0c0911fau;
r[14]=r[4];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0911fau) { target=s->pc; goto dispatch; }
goto P_0c0911fa;
P_0c0911f8: /* original 6e43, guest PC 0x0c0911f8 */
if(!s->budget--) { s->failed_pc=0x0c0911f8u; return 0; }
r[14]=r[4];
goto P_0c0911fa;
P_0c0911fa: /* original d33d, guest PC 0x0c0911fa */
if(!s->budget--) { s->failed_pc=0x0c0911fau; return 0; }
r[3]=read(ram,0x0c0912f0u,4);
goto P_0c0911fc;
P_0c0911fc: /* original 9072, guest PC 0x0c0911fc */
if(!s->budget--) { s->failed_pc=0x0c0911fcu; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0912e4u,2);
goto P_0c0911fe;
P_0c0911fe: /* original 6532, guest PC 0x0c0911fe */
if(!s->budget--) { s->failed_pc=0x0c0911feu; return 0; }
tmp=read(ram,r[3],4);
r[5]=tmp;
goto P_0c091200;
P_0c091200: /* original 54ec, guest PC 0x0c091200 */
if(!s->budget--) { s->failed_pc=0x0c091200u; return 0; }
r[4]=read(ram,r[14]+48,4);
goto P_0c091202;
P_0c091202: /* original 926e, guest PC 0x0c091202 */
if(!s->budget--) { s->failed_pc=0x0c091202u; return 0; }
r[2]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0912e2u,2);
goto P_0c091204;
P_0c091204: /* original 065e, guest PC 0x0c091204 */
if(!s->budget--) { s->failed_pc=0x0c091204u; return 0; }
r[6]=read(ram,r[5]+r[0],4);
goto P_0c091206;
P_0c091206: /* original 242b, guest PC 0x0c091206 */
if(!s->budget--) { s->failed_pc=0x0c091206u; return 0; }
r[4]|=r[2];
goto P_0c091208;
P_0c091208: /* original e204, guest PC 0x0c091208 */
if(!s->budget--) { s->failed_pc=0x0c091208u; return 0; }
r[2]=0x00000004u;
goto P_0c09120a;
P_0c09120a: /* original 2628, guest PC 0x0c09120a */
if(!s->budget--) { s->failed_pc=0x0c09120au; return 0; }
r[17]=(r[17]&~1u)|(((r[6]&r[2])==0)!=0);
goto P_0c09120c;
P_0c09120c: /* original 8b01, guest PC 0x0c09120c */
if(!s->budget--) { s->failed_pc=0x0c09120cu; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c091212; }
goto P_0c09120e;
P_0c09120e: /* original 936a, guest PC 0x0c09120e */
if(!s->budget--) { s->failed_pc=0x0c09120eu; return 0; }
r[3]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0912e6u,2);
goto P_0c091210;
P_0c091210: /* original 243b, guest PC 0x0c091210 */
if(!s->budget--) { s->failed_pc=0x0c091210u; return 0; }
r[4]|=r[3];
goto P_0c091212;
P_0c091212: /* original e60f, guest PC 0x0c091212 */
if(!s->budget--) { s->failed_pc=0x0c091212u; return 0; }
r[6]=0x0000000fu;
goto P_0c091214;
P_0c091214: /* original 1e4c, guest PC 0x0c091214 */
if(!s->budget--) { s->failed_pc=0x0c091214u; return 0; }
write(ram,r[14]+48,r[4],4);
goto P_0c091216;
P_0c091216: /* original d337, guest PC 0x0c091216 */
if(!s->budget--) { s->failed_pc=0x0c091216u; return 0; }
r[3]=read(ram,0x0c0912f4u,4);
goto P_0c091218;
P_0c091218: /* original d437, guest PC 0x0c091218 */
if(!s->budget--) { s->failed_pc=0x0c091218u; return 0; }
r[4]=read(ram,0x0c0912f8u,4);
goto P_0c09121a;
P_0c09121a: /* original 6030, guest PC 0x0c09121a */
if(!s->budget--) { s->failed_pc=0x0c09121au; return 0; }
tmp=(uint32_t)(int32_t)(int8_t)read(ram,r[3],1);
r[0]=tmp;
goto P_0c09121c;
P_0c09121c: /* original 6143, guest PC 0x0c09121c */
if(!s->budget--) { s->failed_pc=0x0c09121cu; return 0; }
r[1]=r[4];
goto P_0c09121e;
P_0c09121e: /* original 9760, guest PC 0x0c09121e */
if(!s->budget--) { s->failed_pc=0x0c09121eu; return 0; }
r[7]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0912e2u,2);
goto P_0c091220;
P_0c091220: /* original 600c, guest PC 0x0c091220 */
if(!s->budget--) { s->failed_pc=0x0c091220u; return 0; }
r[0]=r[0]&255u;
goto P_0c091222;
P_0c091222: /* original 2609, guest PC 0x0c091222 */
if(!s->budget--) { s->failed_pc=0x0c091222u; return 0; }
r[6]&=r[0];
goto P_0c091224;
P_0c091224: /* original 6063, guest PC 0x0c091224 */
if(!s->budget--) { s->failed_pc=0x0c091224u; return 0; }
r[0]=r[6];
goto P_0c091226;
P_0c091226: /* original 4000, guest PC 0x0c091226 */
if(!s->budget--) { s->failed_pc=0x0c091226u; return 0; }
r[17]=(r[17]&~1u)|((r[0]>>31)!=0);
r[0]<<=1;
goto P_0c091228;
P_0c091228: /* original 024d, guest PC 0x0c091228 */
if(!s->budget--) { s->failed_pc=0x0c091228u; return 0; }
r[2]=(uint32_t)(int32_t)(int16_t)read(ram,r[4]+r[0],2);
goto P_0c09122a;
P_0c09122a: /* original 662d, guest PC 0x0c09122a */
if(!s->budget--) { s->failed_pc=0x0c09122au; return 0; }
r[6]=r[2]&65535u;
goto P_0c09122c;
P_0c09122c: /* original 3168, guest PC 0x0c09122c */
if(!s->budget--) { s->failed_pc=0x0c09122cu; return 0; }
r[1]-=r[6];
goto P_0c09122e;
P_0c09122e: /* original 6613, guest PC 0x0c09122e */
if(!s->budget--) { s->failed_pc=0x0c09122eu; return 0; }
r[6]=r[1];
goto P_0c091230;
P_0c091230: /* original bc36, guest PC 0x0c091230 */
if(!s->budget--) { s->failed_pc=0x0c091230u; return 0; }
target=code_base|0x0c090aa0u; r[16]=code_base|0x0c091234u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091234u) { target=s->pc; goto dispatch; }
goto P_0c091234;
P_0c091232: /* original 64e3, guest PC 0x0c091232 */
if(!s->budget--) { s->failed_pc=0x0c091232u; return 0; }
r[4]=r[14];
goto P_0c091234;
P_0c091234: /* original 4f26, guest PC 0x0c091234 */
if(!s->budget--) { s->failed_pc=0x0c091234u; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c091236;
P_0c091236: /* original 9057, guest PC 0x0c091236 */
if(!s->budget--) { s->failed_pc=0x0c091236u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0912e8u,2);
goto P_0c091238;
P_0c091238: /* original e30d, guest PC 0x0c091238 */
if(!s->budget--) { s->failed_pc=0x0c091238u; return 0; }
r[3]=0x0000000du;
goto P_0c09123a;
P_0c09123a: /* original 64e3, guest PC 0x0c09123a */
if(!s->budget--) { s->failed_pc=0x0c09123au; return 0; }
r[4]=r[14];
goto P_0c09123c;
P_0c09123c: /* original 0e34, guest PC 0x0c09123c */
if(!s->budget--) { s->failed_pc=0x0c09123cu; return 0; }
write(ram,r[14]+r[0],r[3],1);
goto P_0c09123e;
P_0c09123e: /* original a000, guest PC 0x0c09123e */
if(!s->budget--) { s->failed_pc=0x0c09123eu; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c091242;
P_0c091240: /* original 6ef6, guest PC 0x0c091240 */
if(!s->budget--) { s->failed_pc=0x0c091240u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c091242;
P_0c091242: /* original 2fe6, guest PC 0x0c091242 */
if(!s->budget--) { s->failed_pc=0x0c091242u; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c091244;
P_0c091244: /* original d12e, guest PC 0x0c091244 */
if(!s->budget--) { s->failed_pc=0x0c091244u; return 0; }
r[1]=read(ram,0x0c091300u,4);
goto P_0c091246;
P_0c091246: /* original 4f22, guest PC 0x0c091246 */
if(!s->budget--) { s->failed_pc=0x0c091246u; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c091248;
P_0c091248: /* original 6212, guest PC 0x0c091248 */
if(!s->budget--) { s->failed_pc=0x0c091248u; return 0; }
tmp=read(ram,r[1],4);
r[2]=tmp;
goto P_0c09124a;
P_0c09124a: /* original d32c, guest PC 0x0c09124a */
if(!s->budget--) { s->failed_pc=0x0c09124au; return 0; }
r[3]=read(ram,0x0c0912fcu,4);
goto P_0c09124c;
P_0c09124c: /* original 2238, guest PC 0x0c09124c */
if(!s->budget--) { s->failed_pc=0x0c09124cu; return 0; }
r[17]=(r[17]&~1u)|(((r[2]&r[3])==0)!=0);
goto P_0c09124e;
P_0c09124e: /* original 8f11, guest PC 0x0c09124e */
if(!s->budget--) { s->failed_pc=0x0c09124eu; return 0; }
cond=r[17]&1u;
r[14]=r[4];
if(!cond) { goto P_0c091274; }
goto P_0c091252;
P_0c091250: /* original 6e43, guest PC 0x0c091250 */
if(!s->budget--) { s->failed_pc=0x0c091250u; return 0; }
r[14]=r[4];
goto P_0c091252;
P_0c091252: /* original d32c, guest PC 0x0c091252 */
if(!s->budget--) { s->failed_pc=0x0c091252u; return 0; }
r[3]=read(ram,0x0c091304u,4);
goto P_0c091254;
P_0c091254: /* original 430b, guest PC 0x0c091254 */
if(!s->budget--) { s->failed_pc=0x0c091254u; return 0; }
target=r[3];
r[16]=code_base|0x0c091258u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091258u) { target=s->pc; goto dispatch; }
goto P_0c091258;
P_0c091256: /* original 64e3, guest PC 0x0c091256 */
if(!s->budget--) { s->failed_pc=0x0c091256u; return 0; }
r[4]=r[14];
goto P_0c091258;
P_0c091258: /* original d22b, guest PC 0x0c091258 */
if(!s->budget--) { s->failed_pc=0x0c091258u; return 0; }
r[2]=read(ram,0x0c091308u,4);
goto P_0c09125a;
P_0c09125a: /* original 420b, guest PC 0x0c09125a */
if(!s->budget--) { s->failed_pc=0x0c09125au; return 0; }
target=r[2];
r[16]=code_base|0x0c09125eu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c09125eu) { target=s->pc; goto dispatch; }
goto P_0c09125e;
P_0c09125c: /* original 64e3, guest PC 0x0c09125c */
if(!s->budget--) { s->failed_pc=0x0c09125cu; return 0; }
r[4]=r[14];
goto P_0c09125e;
P_0c09125e: /* original d32b, guest PC 0x0c09125e */
if(!s->budget--) { s->failed_pc=0x0c09125eu; return 0; }
r[3]=read(ram,0x0c09130cu,4);
goto P_0c091260;
P_0c091260: /* original 430b, guest PC 0x0c091260 */
if(!s->budget--) { s->failed_pc=0x0c091260u; return 0; }
target=r[3];
r[16]=code_base|0x0c091264u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091264u) { target=s->pc; goto dispatch; }
goto P_0c091264;
P_0c091262: /* original 64e3, guest PC 0x0c091262 */
if(!s->budget--) { s->failed_pc=0x0c091262u; return 0; }
r[4]=r[14];
goto P_0c091264;
P_0c091264: /* original bb7c, guest PC 0x0c091264 */
if(!s->budget--) { s->failed_pc=0x0c091264u; return 0; }
target=code_base|0x0c090960u; r[16]=code_base|0x0c091268u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091268u) { target=s->pc; goto dispatch; }
goto P_0c091268;
P_0c091266: /* original 64e3, guest PC 0x0c091266 */
if(!s->budget--) { s->failed_pc=0x0c091266u; return 0; }
r[4]=r[14];
goto P_0c091268;
P_0c091268: /* original d329, guest PC 0x0c091268 */
if(!s->budget--) { s->failed_pc=0x0c091268u; return 0; }
r[3]=read(ram,0x0c091310u,4);
goto P_0c09126a;
P_0c09126a: /* original 430b, guest PC 0x0c09126a */
if(!s->budget--) { s->failed_pc=0x0c09126au; return 0; }
target=r[3];
r[16]=code_base|0x0c09126eu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c09126eu) { target=s->pc; goto dispatch; }
goto P_0c09126e;
P_0c09126c: /* original 64e3, guest PC 0x0c09126c */
if(!s->budget--) { s->failed_pc=0x0c09126cu; return 0; }
r[4]=r[14];
goto P_0c09126e;
P_0c09126e: /* original d229, guest PC 0x0c09126e */
if(!s->budget--) { s->failed_pc=0x0c09126eu; return 0; }
r[2]=read(ram,0x0c091314u,4);
goto P_0c091270;
P_0c091270: /* original 420b, guest PC 0x0c091270 */
if(!s->budget--) { s->failed_pc=0x0c091270u; return 0; }
target=r[2];
r[16]=code_base|0x0c091274u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091274u) { target=s->pc; goto dispatch; }
goto P_0c091274;
P_0c091272: /* original 64e3, guest PC 0x0c091272 */
if(!s->budget--) { s->failed_pc=0x0c091272u; return 0; }
r[4]=r[14];
goto P_0c091274;
P_0c091274: /* original 4f26, guest PC 0x0c091274 */
if(!s->budget--) { s->failed_pc=0x0c091274u; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c091276;
P_0c091276: /* original 000b, guest PC 0x0c091276 */
if(!s->budget--) { s->failed_pc=0x0c091276u; return 0; }
target=r[16];
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
s->pc=target; return ram->oob==0;
P_0c091278: /* original 6ef6, guest PC 0x0c091278 */
if(!s->budget--) { s->failed_pc=0x0c091278u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c09127a;
P_0c09127a: /* original 2fe6, guest PC 0x0c09127a */
if(!s->budget--) { s->failed_pc=0x0c09127au; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c09127c;
P_0c09127c: /* original 4f22, guest PC 0x0c09127c */
if(!s->budget--) { s->failed_pc=0x0c09127cu; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c09127e;
P_0c09127e: /* original d31b, guest PC 0x0c09127e */
if(!s->budget--) { s->failed_pc=0x0c09127eu; return 0; }
r[3]=read(ram,0x0c0912ecu,4);
goto P_0c091280;
P_0c091280: /* original 430b, guest PC 0x0c091280 */
if(!s->budget--) { s->failed_pc=0x0c091280u; return 0; }
target=r[3];
r[16]=code_base|0x0c091284u;
r[14]=r[4];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091284u) { target=s->pc; goto dispatch; }
goto P_0c091284;
P_0c091282: /* original 6e43, guest PC 0x0c091282 */
if(!s->budget--) { s->failed_pc=0x0c091282u; return 0; }
r[14]=r[4];
goto P_0c091284;
P_0c091284: /* original bd02, guest PC 0x0c091284 */
if(!s->budget--) { s->failed_pc=0x0c091284u; return 0; }
target=code_base|0x0c090c8cu; r[16]=code_base|0x0c091288u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c091288u) { target=s->pc; goto dispatch; }
goto P_0c091288;
P_0c091286: /* original 64e3, guest PC 0x0c091286 */
if(!s->budget--) { s->failed_pc=0x0c091286u; return 0; }
r[4]=r[14];
goto P_0c091288;
P_0c091288: /* original 902f, guest PC 0x0c091288 */
if(!s->budget--) { s->failed_pc=0x0c091288u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0912eau,2);
goto P_0c09128a;
P_0c09128a: /* original e30f, guest PC 0x0c09128a */
if(!s->budget--) { s->failed_pc=0x0c09128au; return 0; }
r[3]=0x0000000fu;
goto P_0c09128c;
P_0c09128c: /* original f48d, guest PC 0x0c09128c */
if(!s->budget--) { s->failed_pc=0x0c09128cu; return 0; }
fr[4]=0;
goto P_0c09128e;
P_0c09128e: /* original 64e3, guest PC 0x0c09128e */
if(!s->budget--) { s->failed_pc=0x0c09128eu; return 0; }
r[4]=r[14];
goto P_0c091290;
P_0c091290: /* original fe47, guest PC 0x0c091290 */
if(!s->budget--) { s->failed_pc=0x0c091290u; return 0; }
vf3_matrix_store(s,ram,4,r[14]+r[0]);
goto P_0c091292;
P_0c091292: /* original 9029, guest PC 0x0c091292 */
if(!s->budget--) { s->failed_pc=0x0c091292u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0912e8u,2);
goto P_0c091294;
P_0c091294: /* original 4f26, guest PC 0x0c091294 */
if(!s->budget--) { s->failed_pc=0x0c091294u; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c091296;
P_0c091296: /* original 0e34, guest PC 0x0c091296 */
if(!s->budget--) { s->failed_pc=0x0c091296u; return 0; }
write(ram,r[14]+r[0],r[3],1);
goto P_0c091298;
P_0c091298: /* original a000, guest PC 0x0c091298 */
if(!s->budget--) { s->failed_pc=0x0c091298u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c09129c;
P_0c09129a: /* original 6ef6, guest PC 0x0c09129a */
if(!s->budget--) { s->failed_pc=0x0c09129au; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
goto P_0c09129c;
P_0c09129c: /* original 2fe6, guest PC 0x0c09129c */
if(!s->budget--) { s->failed_pc=0x0c09129cu; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c09129e;
P_0c09129e: /* original 4f22, guest PC 0x0c09129e */
if(!s->budget--) { s->failed_pc=0x0c09129eu; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c0912a0;
P_0c0912a0: /* original d31d, guest PC 0x0c0912a0 */
if(!s->budget--) { s->failed_pc=0x0c0912a0u; return 0; }
r[3]=read(ram,0x0c091318u,4);
goto P_0c0912a2;
P_0c0912a2: /* original 430b, guest PC 0x0c0912a2 */
if(!s->budget--) { s->failed_pc=0x0c0912a2u; return 0; }
target=r[3];
r[16]=code_base|0x0c0912a6u;
r[14]=r[4];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0912a6u) { target=s->pc; goto dispatch; }
goto P_0c0912a6;
P_0c0912a4: /* original 6e43, guest PC 0x0c0912a4 */
if(!s->budget--) { s->failed_pc=0x0c0912a4u; return 0; }
r[14]=r[4];
goto P_0c0912a6;
P_0c0912a6: /* original 2008, guest PC 0x0c0912a6 */
if(!s->budget--) { s->failed_pc=0x0c0912a6u; return 0; }
r[17]=(r[17]&~1u)|(((r[0]&r[0])==0)!=0);
goto P_0c0912a8;
P_0c0912a8: /* original 8918, guest PC 0x0c0912a8 */
if(!s->budget--) { s->failed_pc=0x0c0912a8u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0912dc; }
goto P_0c0912aa;
P_0c0912aa: /* original d115, guest PC 0x0c0912aa */
if(!s->budget--) { s->failed_pc=0x0c0912aau; return 0; }
r[1]=read(ram,0x0c091300u,4);
goto P_0c0912ac;
P_0c0912ac: /* original d313, guest PC 0x0c0912ac */
if(!s->budget--) { s->failed_pc=0x0c0912acu; return 0; }
r[3]=read(ram,0x0c0912fcu,4);
goto P_0c0912ae;
P_0c0912ae: /* original 6212, guest PC 0x0c0912ae */
if(!s->budget--) { s->failed_pc=0x0c0912aeu; return 0; }
tmp=read(ram,r[1],4);
r[2]=tmp;
goto P_0c0912b0;
P_0c0912b0: /* original 2238, guest PC 0x0c0912b0 */
if(!s->budget--) { s->failed_pc=0x0c0912b0u; return 0; }
r[17]=(r[17]&~1u)|(((r[2]&r[3])==0)!=0);
goto P_0c0912b2;
P_0c0912b2: /* original 8b13, guest PC 0x0c0912b2 */
if(!s->budget--) { s->failed_pc=0x0c0912b2u; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0912dc; }
goto P_0c0912b4;
P_0c0912b4: /* original d313, guest PC 0x0c0912b4 */
if(!s->budget--) { s->failed_pc=0x0c0912b4u; return 0; }
r[3]=read(ram,0x0c091304u,4);
goto P_0c0912b6;
P_0c0912b6: /* original 430b, guest PC 0x0c0912b6 */
if(!s->budget--) { s->failed_pc=0x0c0912b6u; return 0; }
target=r[3];
r[16]=code_base|0x0c0912bau;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0912bau) { target=s->pc; goto dispatch; }
goto P_0c0912ba;
P_0c0912b8: /* original 64e3, guest PC 0x0c0912b8 */
if(!s->budget--) { s->failed_pc=0x0c0912b8u; return 0; }
r[4]=r[14];
goto P_0c0912ba;
P_0c0912ba: /* original d213, guest PC 0x0c0912ba */
if(!s->budget--) { s->failed_pc=0x0c0912bau; return 0; }
r[2]=read(ram,0x0c091308u,4);
goto P_0c0912bc;
P_0c0912bc: /* original 420b, guest PC 0x0c0912bc */
if(!s->budget--) { s->failed_pc=0x0c0912bcu; return 0; }
target=r[2];
r[16]=code_base|0x0c0912c0u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0912c0u) { target=s->pc; goto dispatch; }
goto P_0c0912c0;
P_0c0912be: /* original 64e3, guest PC 0x0c0912be */
if(!s->budget--) { s->failed_pc=0x0c0912beu; return 0; }
r[4]=r[14];
goto P_0c0912c0;
P_0c0912c0: /* original d316, guest PC 0x0c0912c0 */
if(!s->budget--) { s->failed_pc=0x0c0912c0u; return 0; }
r[3]=read(ram,0x0c09131cu,4);
goto P_0c0912c2;
P_0c0912c2: /* original 430b, guest PC 0x0c0912c2 */
if(!s->budget--) { s->failed_pc=0x0c0912c2u; return 0; }
target=r[3];
r[16]=code_base|0x0c0912c6u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0912c6u) { target=s->pc; goto dispatch; }
goto P_0c0912c6;
P_0c0912c4: /* original 64e3, guest PC 0x0c0912c4 */
if(!s->budget--) { s->failed_pc=0x0c0912c4u; return 0; }
r[4]=r[14];
goto P_0c0912c6;
P_0c0912c6: /* original d216, guest PC 0x0c0912c6 */
if(!s->budget--) { s->failed_pc=0x0c0912c6u; return 0; }
r[2]=read(ram,0x0c091320u,4);
goto P_0c0912c8;
P_0c0912c8: /* original 420b, guest PC 0x0c0912c8 */
if(!s->budget--) { s->failed_pc=0x0c0912c8u; return 0; }
target=r[2];
r[16]=code_base|0x0c0912ccu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0912ccu) { target=s->pc; goto dispatch; }
goto P_0c0912cc;
P_0c0912ca: /* original 64e3, guest PC 0x0c0912ca */
if(!s->budget--) { s->failed_pc=0x0c0912cau; return 0; }
r[4]=r[14];
goto P_0c0912cc;
P_0c0912cc: /* original b9f3, guest PC 0x0c0912cc */
if(!s->budget--) { s->failed_pc=0x0c0912ccu; return 0; }
target=code_base|0x0c0906b6u; r[16]=code_base|0x0c0912d0u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0912d0u) { target=s->pc; goto dispatch; }
goto P_0c0912d0;
P_0c0912ce: /* original 64e3, guest PC 0x0c0912ce */
if(!s->budget--) { s->failed_pc=0x0c0912ceu; return 0; }
r[4]=r[14];
goto P_0c0912d0;
P_0c0912d0: /* original d20f, guest PC 0x0c0912d0 */
if(!s->budget--) { s->failed_pc=0x0c0912d0u; return 0; }
r[2]=read(ram,0x0c091310u,4);
goto P_0c0912d2;
P_0c0912d2: /* original 420b, guest PC 0x0c0912d2 */
if(!s->budget--) { s->failed_pc=0x0c0912d2u; return 0; }
target=r[2];
r[16]=code_base|0x0c0912d6u;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0912d6u) { target=s->pc; goto dispatch; }
goto P_0c0912d6;
P_0c0912d4: /* original 64e3, guest PC 0x0c0912d4 */
if(!s->budget--) { s->failed_pc=0x0c0912d4u; return 0; }
r[4]=r[14];
goto P_0c0912d6;
P_0c0912d6: /* original d30f, guest PC 0x0c0912d6 */
if(!s->budget--) { s->failed_pc=0x0c0912d6u; return 0; }
r[3]=read(ram,0x0c091314u,4);
goto P_0c0912d8;
P_0c0912d8: /* original 430b, guest PC 0x0c0912d8 */
if(!s->budget--) { s->failed_pc=0x0c0912d8u; return 0; }
target=r[3];
r[16]=code_base|0x0c0912dcu;
r[4]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0912dcu) { target=s->pc; goto dispatch; }
goto P_0c0912dc;
P_0c0912da: /* original 64e3, guest PC 0x0c0912da */
if(!s->budget--) { s->failed_pc=0x0c0912dau; return 0; }
r[4]=r[14];
goto P_0c0912dc;
P_0c0912dc: /* original 4f26, guest PC 0x0c0912dc */
if(!s->budget--) { s->failed_pc=0x0c0912dcu; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c0912de;
P_0c0912de: /* original 000b, guest PC 0x0c0912de */
if(!s->budget--) { s->failed_pc=0x0c0912deu; return 0; }
target=r[16];
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
s->pc=target; return ram->oob==0;
P_0c0912e0: /* original 6ef6, guest PC 0x0c0912e0 */
if(!s->budget--) { s->failed_pc=0x0c0912e0u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
if(!vf3_matrix_family(0x0c0912e2u,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c0912e2u; return 0; } return 1;
P_0c0c863c: /* original 000b, guest PC 0x0c0c863c */
if(!s->budget--) { s->failed_pc=0x0c0c863cu; return 0; }
target=r[16];
s->pc=target; return ram->oob==0;
P_0c0c863e: /* original 0009, guest PC 0x0c0c863e */
if(!s->budget--) { s->failed_pc=0x0c0c863eu; return 0; }
if(!vf3_matrix_family(0x0c0c8640u,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c0c8640u; return 0; } return 1;
unsupported: s->failed_pc=target; return 0;
}
static const uint32_t owned_pcs[]={
0x0c06d70au,0x0c06d70cu,0x0c06d70eu,0x0c06d710u,0x0c06d716u,0x0c06d718u,0x0c06d73cu,0x0c06d73eu,0x0c06d740u,0x0c06d742u,0x0c06d744u,0x0c06d746u,0x0c06d748u,0x0c06d74au,0x0c06d74cu,0x0c06d74eu,
0x0c06d750u,0x0c06d752u,0x0c06d754u,0x0c06d756u,0x0c06d758u,0x0c06d75au,0x0c06d75cu,0x0c06d75eu,0x0c06d760u,0x0c06d762u,0x0c06d764u,0x0c06d766u,0x0c06d768u,0x0c06d76au,0x0c06d76cu,0x0c06d76eu,
0x0c08f548u,0x0c08f54au,0x0c08f54cu,0x0c08f54eu,0x0c08f550u,0x0c08f552u,0x0c08f554u,0x0c08f556u,0x0c08f558u,0x0c08f55au,0x0c08f55cu,0x0c08f55eu,0x0c08f560u,0x0c08f562u,0x0c08f564u,0x0c08f566u,
0x0c08f568u,0x0c08f56au,0x0c08f56cu,0x0c08f56eu,0x0c08f570u,0x0c08f572u,0x0c08f574u,0x0c08f576u,0x0c08f578u,0x0c08f57au,0x0c08f57cu,0x0c08f57eu,0x0c08f580u,0x0c08f5beu,0x0c08f5c0u,0x0c090e10u,
0x0c090e12u,0x0c090e14u,0x0c090e16u,0x0c090e18u,0x0c090e1au,0x0c090e1cu,0x0c090e1eu,0x0c090e20u,0x0c090e22u,0x0c090e24u,0x0c090e26u,0x0c090e28u,0x0c090e2au,0x0c090e2cu,0x0c090e2eu,0x0c090e30u,
0x0c090e32u,0x0c090e34u,0x0c090e36u,0x0c090e38u,0x0c090e3au,0x0c090e3cu,0x0c090e3eu,0x0c090e40u,0x0c090e42u,0x0c090e44u,0x0c090e46u,0x0c090e48u,0x0c090e4au,0x0c090e4cu,0x0c090e4eu,0x0c090e50u,
0x0c090e52u,0x0c090e54u,0x0c090e56u,0x0c090e58u,0x0c090e5au,0x0c090e5cu,0x0c090e5eu,0x0c090e60u,0x0c090e62u,0x0c090e64u,0x0c090e66u,0x0c090e68u,0x0c090e6au,0x0c090e6cu,0x0c090e6eu,0x0c090e70u,
0x0c090e72u,0x0c090e74u,0x0c090e76u,0x0c090e78u,0x0c090e7au,0x0c090e7cu,0x0c090e7eu,0x0c090e80u,0x0c090e82u,0x0c090e84u,0x0c090e86u,0x0c090e88u,0x0c090e8au,0x0c090e8cu,0x0c090e8eu,0x0c090e90u,
0x0c090e92u,0x0c090e94u,0x0c090e96u,0x0c090e98u,0x0c090e9au,0x0c090e9cu,0x0c090e9eu,0x0c090ea0u,0x0c090ea2u,0x0c090ea4u,0x0c090ea6u,0x0c090ea8u,0x0c090eaau,0x0c090eacu,0x0c090eaeu,0x0c090eb0u,
0x0c090eb2u,0x0c090eb4u,0x0c090eb6u,0x0c090eb8u,0x0c090ebau,0x0c090ebcu,0x0c090ebeu,0x0c090ec0u,0x0c090ec2u,0x0c090ec4u,0x0c090ec6u,0x0c090ec8u,0x0c090ecau,0x0c090eccu,0x0c090eceu,0x0c090ed0u,
0x0c090ed2u,0x0c090ed4u,0x0c090ed6u,0x0c090ed8u,0x0c090edau,0x0c090edcu,0x0c090edeu,0x0c090ee0u,0x0c090ee2u,0x0c090ee4u,0x0c090ee6u,0x0c090ee8u,0x0c090eeau,0x0c090eecu,0x0c090eeeu,0x0c090ef0u,
0x0c090ef2u,0x0c090ef4u,0x0c090ef6u,0x0c090ef8u,0x0c090efau,0x0c090efcu,0x0c090efeu,0x0c090f00u,0x0c090f02u,0x0c090f04u,0x0c090f06u,0x0c090f08u,0x0c090f0au,0x0c090f0cu,0x0c090f0eu,0x0c090f10u,
0x0c090f12u,0x0c090f14u,0x0c090f16u,0x0c090f18u,0x0c090f1au,0x0c090f1cu,0x0c090f1eu,0x0c090f20u,0x0c090f22u,0x0c090f24u,0x0c090f26u,0x0c090f28u,0x0c090f2au,0x0c090f2cu,0x0c090f2eu,0x0c090f30u,
0x0c090f32u,0x0c090f34u,0x0c090f36u,0x0c090f38u,0x0c090f3au,0x0c090f3cu,0x0c0910bcu,0x0c0910beu,0x0c0910c0u,0x0c0910c2u,0x0c0910c4u,0x0c0910c6u,0x0c0910c8u,0x0c0910cau,0x0c0910ccu,0x0c0910ceu,
0x0c0910d0u,0x0c0910d2u,0x0c0910d4u,0x0c0910d6u,0x0c0910d8u,0x0c0910dau,0x0c0910dcu,0x0c0910deu,0x0c0910e0u,0x0c0910e2u,0x0c0910e4u,0x0c0910e6u,0x0c0910e8u,0x0c0910eau,0x0c0910ecu,0x0c0910eeu,
0x0c0910f0u,0x0c0910f2u,0x0c0910f4u,0x0c0910f6u,0x0c0910f8u,0x0c0910fau,0x0c0910fcu,0x0c0910feu,0x0c091100u,0x0c091102u,0x0c091104u,0x0c091106u,0x0c091108u,0x0c09110au,0x0c09110cu,0x0c09110eu,
0x0c091110u,0x0c091112u,0x0c091114u,0x0c091116u,0x0c091118u,0x0c09111au,0x0c09111cu,0x0c09111eu,0x0c091120u,0x0c091122u,0x0c091124u,0x0c091126u,0x0c091128u,0x0c09112au,0x0c09112cu,0x0c09112eu,
0x0c091130u,0x0c091132u,0x0c091134u,0x0c091136u,0x0c091138u,0x0c09113au,0x0c09113cu,0x0c09113eu,0x0c091140u,0x0c091142u,0x0c091144u,0x0c091146u,0x0c091148u,0x0c09114au,0x0c09114cu,0x0c09114eu,
0x0c091150u,0x0c091152u,0x0c091154u,0x0c091156u,0x0c091158u,0x0c09115au,0x0c09115cu,0x0c09115eu,0x0c091160u,0x0c091162u,0x0c091164u,0x0c091166u,0x0c091168u,0x0c09116au,0x0c09116cu,0x0c09116eu,
0x0c091170u,0x0c091172u,0x0c091174u,0x0c091176u,0x0c091178u,0x0c09117au,0x0c09117cu,0x0c09117eu,0x0c091180u,0x0c091182u,0x0c091184u,0x0c091186u,0x0c091188u,0x0c09118au,0x0c09118cu,0x0c09118eu,
0x0c091190u,0x0c091192u,0x0c091194u,0x0c091196u,0x0c091198u,0x0c09119au,0x0c09119cu,0x0c09119eu,0x0c0911a0u,0x0c0911a2u,0x0c0911a4u,0x0c0911a6u,0x0c0911a8u,0x0c0911aau,0x0c0911acu,0x0c0911aeu,
0x0c0911b0u,0x0c0911b2u,0x0c0911b4u,0x0c0911b6u,0x0c0911f0u,0x0c0911f2u,0x0c0911f4u,0x0c0911f6u,0x0c0911f8u,0x0c0911fau,0x0c0911fcu,0x0c0911feu,0x0c091200u,0x0c091202u,0x0c091204u,0x0c091206u,
0x0c091208u,0x0c09120au,0x0c09120cu,0x0c09120eu,0x0c091210u,0x0c091212u,0x0c091214u,0x0c091216u,0x0c091218u,0x0c09121au,0x0c09121cu,0x0c09121eu,0x0c091220u,0x0c091222u,0x0c091224u,0x0c091226u,
0x0c091228u,0x0c09122au,0x0c09122cu,0x0c09122eu,0x0c091230u,0x0c091232u,0x0c091234u,0x0c091236u,0x0c091238u,0x0c09123au,0x0c09123cu,0x0c09123eu,0x0c091240u,0x0c091242u,0x0c091244u,0x0c091246u,
0x0c091248u,0x0c09124au,0x0c09124cu,0x0c09124eu,0x0c091250u,0x0c091252u,0x0c091254u,0x0c091256u,0x0c091258u,0x0c09125au,0x0c09125cu,0x0c09125eu,0x0c091260u,0x0c091262u,0x0c091264u,0x0c091266u,
0x0c091268u,0x0c09126au,0x0c09126cu,0x0c09126eu,0x0c091270u,0x0c091272u,0x0c091274u,0x0c091276u,0x0c091278u,0x0c09127au,0x0c09127cu,0x0c09127eu,0x0c091280u,0x0c091282u,0x0c091284u,0x0c091286u,
0x0c091288u,0x0c09128au,0x0c09128cu,0x0c09128eu,0x0c091290u,0x0c091292u,0x0c091294u,0x0c091296u,0x0c091298u,0x0c09129au,0x0c09129cu,0x0c09129eu,0x0c0912a0u,0x0c0912a2u,0x0c0912a4u,0x0c0912a6u,
0x0c0912a8u,0x0c0912aau,0x0c0912acu,0x0c0912aeu,0x0c0912b0u,0x0c0912b2u,0x0c0912b4u,0x0c0912b6u,0x0c0912b8u,0x0c0912bau,0x0c0912bcu,0x0c0912beu,0x0c0912c0u,0x0c0912c2u,0x0c0912c4u,0x0c0912c6u,
0x0c0912c8u,0x0c0912cau,0x0c0912ccu,0x0c0912ceu,0x0c0912d0u,0x0c0912d2u,0x0c0912d4u,0x0c0912d6u,0x0c0912d8u,0x0c0912dau,0x0c0912dcu,0x0c0912deu,0x0c0912e0u,0x0c0c863cu,0x0c0c863eu,
};
static const uint32_t claim_pcs[]={
0x0c06d70au,0x0c06d70cu,0x0c06d70eu,0x0c06d710u,0x0c06d716u,0x0c06d718u,0x0c06d73cu,0x0c06d73eu,0x0c06d740u,0x0c06d742u,0x0c06d744u,0x0c06d746u,0x0c06d748u,0x0c06d74au,0x0c06d74cu,0x0c06d74eu,
0x0c06d750u,0x0c06d752u,0x0c06d754u,0x0c06d756u,0x0c06d758u,0x0c06d75au,0x0c06d75cu,0x0c06d75eu,0x0c06d760u,0x0c06d762u,0x0c06d764u,0x0c06d766u,0x0c06d768u,0x0c06d76au,0x0c06d76cu,0x0c06d76eu,
0x0c08f548u,0x0c08f54au,0x0c08f54cu,0x0c08f54eu,0x0c08f550u,0x0c08f552u,0x0c08f554u,0x0c08f556u,0x0c08f558u,0x0c08f55au,0x0c08f55cu,0x0c08f55eu,0x0c08f560u,0x0c08f562u,0x0c08f564u,0x0c08f566u,
0x0c08f568u,0x0c08f56au,0x0c08f56cu,0x0c08f56eu,0x0c08f570u,0x0c08f572u,0x0c08f574u,0x0c08f576u,0x0c08f578u,0x0c08f57au,0x0c08f57cu,0x0c08f57eu,0x0c08f580u,0x0c08f5beu,0x0c08f5c0u,0x0c090e10u,
0x0c090e12u,0x0c090e14u,0x0c090e16u,0x0c090e18u,0x0c090e1au,0x0c090e1cu,0x0c090e1eu,0x0c090e20u,0x0c090e22u,0x0c090e24u,0x0c090e26u,0x0c090e28u,0x0c090e2au,0x0c090e2cu,0x0c090e2eu,0x0c090e30u,
0x0c090e32u,0x0c090e34u,0x0c090e36u,0x0c090e38u,0x0c090e3au,0x0c090e3cu,0x0c090e3eu,0x0c090e40u,0x0c090e42u,0x0c090e44u,0x0c090e46u,0x0c090e48u,0x0c090e4au,0x0c090e4cu,0x0c090e4eu,0x0c090e50u,
0x0c090e52u,0x0c090e54u,0x0c090e56u,0x0c090e58u,0x0c090e5au,0x0c090e5cu,0x0c090e5eu,0x0c090e60u,0x0c090e62u,0x0c090e64u,0x0c090e66u,0x0c090e68u,0x0c090e6au,0x0c090e6cu,0x0c090e6eu,0x0c090e70u,
0x0c090e72u,0x0c090e74u,0x0c090e76u,0x0c090e78u,0x0c090e7au,0x0c090e7cu,0x0c090e7eu,0x0c090e80u,0x0c090e82u,0x0c090e84u,0x0c090e86u,0x0c090e88u,0x0c090e8au,0x0c090e8cu,0x0c090e8eu,0x0c090e90u,
0x0c090e92u,0x0c090e94u,0x0c090e96u,0x0c090e98u,0x0c090e9au,0x0c090e9cu,0x0c090e9eu,0x0c090ea0u,0x0c090ea2u,0x0c090ea4u,0x0c090ea6u,0x0c090ea8u,0x0c090eaau,0x0c090eacu,0x0c090eaeu,0x0c090eb0u,
0x0c090eb2u,0x0c090eb4u,0x0c090eb6u,0x0c090eb8u,0x0c090ebau,0x0c090ebcu,0x0c090ebeu,0x0c090ec0u,0x0c090ec2u,0x0c090ec4u,0x0c090ec6u,0x0c090ec8u,0x0c090ecau,0x0c090eccu,0x0c090eceu,0x0c090ed0u,
0x0c090ed2u,0x0c090ed4u,0x0c090ed6u,0x0c090ed8u,0x0c090edau,0x0c090edcu,0x0c090edeu,0x0c090ee0u,0x0c090ee2u,0x0c090ee4u,0x0c090ee6u,0x0c090ee8u,0x0c090eeau,0x0c090eecu,0x0c090eeeu,0x0c090ef0u,
0x0c090ef2u,0x0c090ef4u,0x0c090ef6u,0x0c090ef8u,0x0c090efau,0x0c090efcu,0x0c090efeu,0x0c090f00u,0x0c090f02u,0x0c090f04u,0x0c090f06u,0x0c090f08u,0x0c090f0au,0x0c0910bcu,0x0c091140u,0x0c0911f0u,
0x0c09127au,0x0c0c863cu,0x0c0c863eu,
};
int vf3_camera_dispatch_recovery_contains(uint32_t pc) {
pc&=0x1fffffffu; unsigned lo=0,hi=sizeof(claim_pcs)/sizeof(claim_pcs[0]);
while(lo<hi) { unsigned mid=lo+(hi-lo)/2; if(claim_pcs[mid]<pc) lo=mid+1; else hi=mid; }
return lo<sizeof(claim_pcs)/sizeof(claim_pcs[0]) && claim_pcs[lo]==pc;
}
