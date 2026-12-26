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
int vf3_arcade_setup_ref(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
uint32_t *r=s->v,*fr=r+21,*xf=r+37,target=entry,cond=0,tmp=0; uint64_t wide=0;
/* The code base is the mirror the code runs under: 0x0c, 0x8c or 0xac.  A call hands the callee the mirror it jumped to (the router masks the entry PC to 29 bits, which loses it); a direct entry falls back to the alias the caller left in the link register. */
uint32_t code_base=(vf3_matrix_call_alias_pc==(entry&0x1fffffffu))?vf3_matrix_call_alias:(((entry&0xff000000u)==0x8c000000u)?(((r[16]&0xff000000u)==0x0c000000u)?0x0c000000u:0x8c000000u):(entry&0xff000000u));
dispatch:
if(!s->budget--) goto unsupported;
switch(target&0x1fffffffu) {
case 0x0c0c72d4u: goto P_0c0c72d4;
case 0x0c0c72d6u: goto P_0c0c72d6;
case 0x0c0c72d8u: goto P_0c0c72d8;
case 0x0c0c72dau: goto P_0c0c72da;
case 0x0c0c72dcu: goto P_0c0c72dc;
case 0x0c0c72deu: goto P_0c0c72de;
case 0x0c0c72e0u: goto P_0c0c72e0;
case 0x0c0c72e2u: goto P_0c0c72e2;
case 0x0c0c72e4u: goto P_0c0c72e4;
case 0x0c0c72e6u: goto P_0c0c72e6;
case 0x0c0c72e8u: goto P_0c0c72e8;
case 0x0c0c72eau: goto P_0c0c72ea;
case 0x0c0c72ecu: goto P_0c0c72ec;
case 0x0c0c72eeu: goto P_0c0c72ee;
case 0x0c0c72f0u: goto P_0c0c72f0;
case 0x0c0c72f2u: goto P_0c0c72f2;
case 0x0c0c72f4u: goto P_0c0c72f4;
case 0x0c0c72f6u: goto P_0c0c72f6;
case 0x0c0c72f8u: goto P_0c0c72f8;
case 0x0c0c72fau: goto P_0c0c72fa;
case 0x0c0c72fcu: goto P_0c0c72fc;
case 0x0c0c72feu: goto P_0c0c72fe;
case 0x0c0c7300u: goto P_0c0c7300;
case 0x0c0c7302u: goto P_0c0c7302;
case 0x0c0c7304u: goto P_0c0c7304;
case 0x0c0c7306u: goto P_0c0c7306;
case 0x0c0c7308u: goto P_0c0c7308;
case 0x0c0c730au: goto P_0c0c730a;
case 0x0c0c730cu: goto P_0c0c730c;
case 0x0c0c730eu: goto P_0c0c730e;
case 0x0c0c7310u: goto P_0c0c7310;
case 0x0c0c7312u: goto P_0c0c7312;
case 0x0c0c7314u: goto P_0c0c7314;
case 0x0c0c7316u: goto P_0c0c7316;
case 0x0c0c7318u: goto P_0c0c7318;
case 0x0c0c731au: goto P_0c0c731a;
case 0x0c0c731cu: goto P_0c0c731c;
case 0x0c0c731eu: goto P_0c0c731e;
case 0x0c0c7320u: goto P_0c0c7320;
case 0x0c0c7322u: goto P_0c0c7322;
case 0x0c0c7324u: goto P_0c0c7324;
case 0x0c0c7326u: goto P_0c0c7326;
case 0x0c0c7328u: goto P_0c0c7328;
case 0x0c0c732au: goto P_0c0c732a;
case 0x0c0c732cu: goto P_0c0c732c;
case 0x0c0c732eu: goto P_0c0c732e;
case 0x0c0c7330u: goto P_0c0c7330;
case 0x0c0c7332u: goto P_0c0c7332;
case 0x0c0c7334u: goto P_0c0c7334;
case 0x0c0c7336u: goto P_0c0c7336;
case 0x0c0c7338u: goto P_0c0c7338;
case 0x0c0c733au: goto P_0c0c733a;
case 0x0c0c733cu: goto P_0c0c733c;
case 0x0c0c733eu: goto P_0c0c733e;
case 0x0c0c7340u: goto P_0c0c7340;
case 0x0c0c7342u: goto P_0c0c7342;
case 0x0c0c7344u: goto P_0c0c7344;
case 0x0c0c7346u: goto P_0c0c7346;
case 0x0c0c7348u: goto P_0c0c7348;
case 0x0c0c734au: goto P_0c0c734a;
case 0x0c0c734cu: goto P_0c0c734c;
case 0x0c0c734eu: goto P_0c0c734e;
case 0x0c0c7350u: goto P_0c0c7350;
case 0x0c0c7352u: goto P_0c0c7352;
case 0x0c0c7354u: goto P_0c0c7354;
case 0x0c0c7356u: goto P_0c0c7356;
case 0x0c0c7358u: goto P_0c0c7358;
case 0x0c0c735au: goto P_0c0c735a;
case 0x0c0c735cu: goto P_0c0c735c;
case 0x0c0c735eu: goto P_0c0c735e;
case 0x0c0c7360u: goto P_0c0c7360;
case 0x0c0c7362u: goto P_0c0c7362;
case 0x0c0c7364u: goto P_0c0c7364;
case 0x0c0c7366u: goto P_0c0c7366;
case 0x0c0c7368u: goto P_0c0c7368;
case 0x0c0c736au: goto P_0c0c736a;
case 0x0c0c736cu: goto P_0c0c736c;
case 0x0c0c736eu: goto P_0c0c736e;
case 0x0c0c7370u: goto P_0c0c7370;
case 0x0c0c7372u: goto P_0c0c7372;
case 0x0c0c7374u: goto P_0c0c7374;
case 0x0c0c7376u: goto P_0c0c7376;
case 0x0c0c7378u: goto P_0c0c7378;
case 0x0c0c737au: goto P_0c0c737a;
case 0x0c0c7398u: goto P_0c0c7398;
case 0x0c0c739au: goto P_0c0c739a;
case 0x0c0c739cu: goto P_0c0c739c;
case 0x0c0c739eu: goto P_0c0c739e;
case 0x0c0c73a0u: goto P_0c0c73a0;
case 0x0c0c73a2u: goto P_0c0c73a2;
case 0x0c0c73a4u: goto P_0c0c73a4;
case 0x0c0c73a6u: goto P_0c0c73a6;
case 0x0c0c73a8u: goto P_0c0c73a8;
case 0x0c0c73aau: goto P_0c0c73aa;
case 0x0c0c73acu: goto P_0c0c73ac;
case 0x0c0c73aeu: goto P_0c0c73ae;
case 0x0c0c73b0u: goto P_0c0c73b0;
case 0x0c0c73b2u: goto P_0c0c73b2;
case 0x0c0c73b4u: goto P_0c0c73b4;
case 0x0c0c73b6u: goto P_0c0c73b6;
case 0x0c0c73b8u: goto P_0c0c73b8;
case 0x0c0c73bau: goto P_0c0c73ba;
case 0x0c0c73bcu: goto P_0c0c73bc;
case 0x0c0c73beu: goto P_0c0c73be;
case 0x0c0c73c0u: goto P_0c0c73c0;
case 0x0c0c73c2u: goto P_0c0c73c2;
case 0x0c0c73c4u: goto P_0c0c73c4;
case 0x0c0c73c6u: goto P_0c0c73c6;
case 0x0c0c73c8u: goto P_0c0c73c8;
case 0x0c0c73cau: goto P_0c0c73ca;
case 0x0c0c73ccu: goto P_0c0c73cc;
case 0x0c0c73ceu: goto P_0c0c73ce;
case 0x0c0c73d0u: goto P_0c0c73d0;
case 0x0c0c73d2u: goto P_0c0c73d2;
case 0x0c0c73d4u: goto P_0c0c73d4;
case 0x0c0c73d6u: goto P_0c0c73d6;
case 0x0c0c73d8u: goto P_0c0c73d8;
case 0x0c0c73dau: goto P_0c0c73da;
case 0x0c0c73dcu: goto P_0c0c73dc;
case 0x0c0c73deu: goto P_0c0c73de;
case 0x0c0c73e0u: goto P_0c0c73e0;
case 0x0c0c73e2u: goto P_0c0c73e2;
case 0x0c0c73e4u: goto P_0c0c73e4;
case 0x0c0c73e6u: goto P_0c0c73e6;
case 0x0c0c73e8u: goto P_0c0c73e8;
case 0x0c0c73eau: goto P_0c0c73ea;
case 0x0c0c73ecu: goto P_0c0c73ec;
case 0x0c0c73eeu: goto P_0c0c73ee;
case 0x0c0c73f0u: goto P_0c0c73f0;
case 0x0c0c73f2u: goto P_0c0c73f2;
case 0x0c0c73f4u: goto P_0c0c73f4;
case 0x0c0c73f6u: goto P_0c0c73f6;
case 0x0c0c73f8u: goto P_0c0c73f8;
case 0x0c0c73fau: goto P_0c0c73fa;
case 0x0c0c73fcu: goto P_0c0c73fc;
case 0x0c0c73feu: goto P_0c0c73fe;
case 0x0c0c7400u: goto P_0c0c7400;
case 0x0c0c7402u: goto P_0c0c7402;
case 0x0c0c7404u: goto P_0c0c7404;
case 0x0c0c7406u: goto P_0c0c7406;
case 0x0c0c7408u: goto P_0c0c7408;
case 0x0c0c740au: goto P_0c0c740a;
case 0x0c0c740cu: goto P_0c0c740c;
case 0x0c0c740eu: goto P_0c0c740e;
case 0x0c0c7410u: goto P_0c0c7410;
case 0x0c0c7412u: goto P_0c0c7412;
case 0x0c0c7414u: goto P_0c0c7414;
case 0x0c0c7416u: goto P_0c0c7416;
case 0x0c0c7418u: goto P_0c0c7418;
case 0x0c0c741au: goto P_0c0c741a;
case 0x0c0c741cu: goto P_0c0c741c;
case 0x0c0c741eu: goto P_0c0c741e;
case 0x0c0c7420u: goto P_0c0c7420;
case 0x0c0c7422u: goto P_0c0c7422;
case 0x0c0c7424u: goto P_0c0c7424;
case 0x0c0c7426u: goto P_0c0c7426;
case 0x0c0c7428u: goto P_0c0c7428;
case 0x0c0c742au: goto P_0c0c742a;
case 0x0c0c742cu: goto P_0c0c742c;
case 0x0c0c742eu: goto P_0c0c742e;
case 0x0c0c7430u: goto P_0c0c7430;
case 0x0c0c7432u: goto P_0c0c7432;
case 0x0c0c7434u: goto P_0c0c7434;
case 0x0c0c7436u: goto P_0c0c7436;
case 0x0c0c7438u: goto P_0c0c7438;
case 0x0c0c743au: goto P_0c0c743a;
case 0x0c0c743cu: goto P_0c0c743c;
case 0x0c0c743eu: goto P_0c0c743e;
case 0x0c0c7440u: goto P_0c0c7440;
case 0x0c0c7442u: goto P_0c0c7442;
case 0x0c0c7444u: goto P_0c0c7444;
case 0x0c0c7446u: goto P_0c0c7446;
case 0x0c0c7448u: goto P_0c0c7448;
case 0x0c0c744au: goto P_0c0c744a;
case 0x0c0c744cu: goto P_0c0c744c;
case 0x0c0c744eu: goto P_0c0c744e;
case 0x0c0c7450u: goto P_0c0c7450;
case 0x0c0c7452u: goto P_0c0c7452;
case 0x0c0c7454u: goto P_0c0c7454;
case 0x0c0c7456u: goto P_0c0c7456;
case 0x0c0c7458u: goto P_0c0c7458;
case 0x0c0c745au: goto P_0c0c745a;
case 0x0c0c745cu: goto P_0c0c745c;
case 0x0c0c745eu: goto P_0c0c745e;
case 0x0c0c7460u: goto P_0c0c7460;
case 0x0c0c7462u: goto P_0c0c7462;
case 0x0c0c7464u: goto P_0c0c7464;
case 0x0c0c7466u: goto P_0c0c7466;
case 0x0c0c7468u: goto P_0c0c7468;
case 0x0c0c746au: goto P_0c0c746a;
case 0x0c0c746cu: goto P_0c0c746c;
case 0x0c0c746eu: goto P_0c0c746e;
case 0x0c0c7470u: goto P_0c0c7470;
case 0x0c0c7472u: goto P_0c0c7472;
case 0x0c0c7474u: goto P_0c0c7474;
case 0x0c0c7476u: goto P_0c0c7476;
case 0x0c0c7478u: goto P_0c0c7478;
case 0x0c0c747au: goto P_0c0c747a;
case 0x0c0c747cu: goto P_0c0c747c;
case 0x0c0c747eu: goto P_0c0c747e;
case 0x0c0c7480u: goto P_0c0c7480;
case 0x0c0c7482u: goto P_0c0c7482;
case 0x0c0c7484u: goto P_0c0c7484;
case 0x0c0c7486u: goto P_0c0c7486;
case 0x0c0c7488u: goto P_0c0c7488;
case 0x0c0c748au: goto P_0c0c748a;
case 0x0c0c748cu: goto P_0c0c748c;
case 0x0c0c748eu: goto P_0c0c748e;
case 0x0c0c7490u: goto P_0c0c7490;
case 0x0c0c7492u: goto P_0c0c7492;
default: vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!s->lost_pc) s->lost_pc=target; if(!vf3_matrix_family(target,s,ram)) return 0; return 1;
}
P_0c0c72d4: /* original 2fe6, guest PC 0x0c0c72d4 */
if(!s->budget--) { s->failed_pc=0x0c0c72d4u; return 0; }
tmp=r[14]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c0c72d6;
P_0c0c72d6: /* original e029, guest PC 0x0c0c72d6 */
if(!s->budget--) { s->failed_pc=0x0c0c72d6u; return 0; }
r[0]=0x00000029u;
goto P_0c0c72d8;
P_0c0c72d8: /* original 2fd6, guest PC 0x0c0c72d8 */
if(!s->budget--) { s->failed_pc=0x0c0c72d8u; return 0; }
tmp=r[13]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c0c72da;
P_0c0c72da: /* original 2fc6, guest PC 0x0c0c72da */
if(!s->budget--) { s->failed_pc=0x0c0c72dau; return 0; }
tmp=r[12]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c0c72dc;
P_0c0c72dc: /* original 2fb6, guest PC 0x0c0c72dc */
if(!s->budget--) { s->failed_pc=0x0c0c72dcu; return 0; }
tmp=r[11]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c0c72de;
P_0c0c72de: /* original 2fa6, guest PC 0x0c0c72de */
if(!s->budget--) { s->failed_pc=0x0c0c72deu; return 0; }
tmp=r[10]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c0c72e0;
P_0c0c72e0: /* original 2f96, guest PC 0x0c0c72e0 */
if(!s->budget--) { s->failed_pc=0x0c0c72e0u; return 0; }
tmp=r[9]; r[15]-=4; write(ram,r[15],tmp,4);
goto P_0c0c72e2;
P_0c0c72e2: /* original 4f22, guest PC 0x0c0c72e2 */
if(!s->budget--) { s->failed_pc=0x0c0c72e2u; return 0; }
r[15]-=4; write(ram,r[15],r[16],4);
goto P_0c0c72e4;
P_0c0c72e4: /* original de26, guest PC 0x0c0c72e4 */
if(!s->budget--) { s->failed_pc=0x0c0c72e4u; return 0; }
r[14]=read(ram,0x0c0c7380u,4);
goto P_0c0c72e6;
P_0c0c72e6: /* original dc27, guest PC 0x0c0c72e6 */
if(!s->budget--) { s->failed_pc=0x0c0c72e6u; return 0; }
r[12]=read(ram,0x0c0c7384u,4);
goto P_0c0c72e8;
P_0c0c72e8: /* original 4f12, guest PC 0x0c0c72e8 */
if(!s->budget--) { s->failed_pc=0x0c0c72e8u; return 0; }
r[15]-=4; write(ram,r[15],r[19],4);
goto P_0c0c72ea;
P_0c0c72ea: /* original 0bec, guest PC 0x0c0c72ea */
if(!s->budget--) { s->failed_pc=0x0c0c72eau; return 0; }
r[11]=(uint32_t)(int32_t)(int8_t)read(ram,r[14]+r[0],1);
goto P_0c0c72ec;
P_0c0c72ec: /* original e02b, guest PC 0x0c0c72ec */
if(!s->budget--) { s->failed_pc=0x0c0c72ecu; return 0; }
r[0]=0x0000002bu;
goto P_0c0c72ee;
P_0c0c72ee: /* original 03ec, guest PC 0x0c0c72ee */
if(!s->budget--) { s->failed_pc=0x0c0c72eeu; return 0; }
r[3]=(uint32_t)(int32_t)(int8_t)read(ram,r[14]+r[0],1);
goto P_0c0c72f0;
P_0c0c72f0: /* original 6bbc, guest PC 0x0c0c72f0 */
if(!s->budget--) { s->failed_pc=0x0c0c72f0u; return 0; }
r[11]=r[11]&255u;
goto P_0c0c72f2;
P_0c0c72f2: /* original 60b3, guest PC 0x0c0c72f2 */
if(!s->budget--) { s->failed_pc=0x0c0c72f2u; return 0; }
r[0]=r[11];
goto P_0c0c72f4;
P_0c0c72f4: /* original 7ff8, guest PC 0x0c0c72f4 */
if(!s->budget--) { s->failed_pc=0x0c0c72f4u; return 0; }
r[15]+=0xfffffff8u;
goto P_0c0c72f6;
P_0c0c72f6: /* original 8803, guest PC 0x0c0c72f6 */
if(!s->budget--) { s->failed_pc=0x0c0c72f6u; return 0; }
r[17]=(r[17]&~1u)|((r[0]==0x00000003u)!=0);
goto P_0c0c72f8;
P_0c0c72f8: /* original 2f32, guest PC 0x0c0c72f8 */
if(!s->budget--) { s->failed_pc=0x0c0c72f8u; return 0; }
write(ram,r[15],r[3],4);
goto P_0c0c72fa;
P_0c0c72fa: /* original da23, guest PC 0x0c0c72fa */
if(!s->budget--) { s->failed_pc=0x0c0c72fau; return 0; }
r[10]=read(ram,0x0c0c7388u,4);
goto P_0c0c72fc;
P_0c0c72fc: /* original 8b01, guest PC 0x0c0c72fc */
if(!s->budget--) { s->failed_pc=0x0c0c72fcu; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0c7302; }
goto P_0c0c72fe;
P_0c0c72fe: /* original a0a8, guest PC 0x0c0c72fe */
if(!s->budget--) { s->failed_pc=0x0c0c72feu; return 0; }
goto P_0c0c7452;
P_0c0c7300: /* original 0009, guest PC 0x0c0c7300 */
if(!s->budget--) { s->failed_pc=0x0c0c7300u; return 0; }
goto P_0c0c7302;
P_0c0c7302: /* original 64c3, guest PC 0x0c0c7302 */
if(!s->budget--) { s->failed_pc=0x0c0c7302u; return 0; }
r[4]=r[12];
goto P_0c0c7304;
P_0c0c7304: /* original 4a0b, guest PC 0x0c0c7304 */
if(!s->budget--) { s->failed_pc=0x0c0c7304u; return 0; }
target=r[10];
r[16]=code_base|0x0c0c7308u;
r[4]+=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0c7308u) { target=s->pc; goto dispatch; }
goto P_0c0c7308;
P_0c0c7306: /* original 7401, guest PC 0x0c0c7306 */
if(!s->budget--) { s->failed_pc=0x0c0c7306u; return 0; }
r[4]+=0x00000001u;
goto P_0c0c7308;
P_0c0c7308: /* original e904, guest PC 0x0c0c7308 */
if(!s->budget--) { s->failed_pc=0x0c0c7308u; return 0; }
r[9]=0x00000004u;
goto P_0c0c730a;
P_0c0c730a: /* original 640c, guest PC 0x0c0c730a */
if(!s->budget--) { s->failed_pc=0x0c0c730au; return 0; }
r[4]=r[0]&255u;
goto P_0c0c730c;
P_0c0c730c: /* original 1e4f, guest PC 0x0c0c730c */
if(!s->budget--) { s->failed_pc=0x0c0c730cu; return 0; }
write(ram,r[14]+60,r[4],4);
goto P_0c0c730e;
P_0c0c730e: /* original 53e2, guest PC 0x0c0c730e */
if(!s->budget--) { s->failed_pc=0x0c0c730eu; return 0; }
r[3]=read(ram,r[14]+8,4);
goto P_0c0c7310;
P_0c0c7310: /* original 2398, guest PC 0x0c0c7310 */
if(!s->budget--) { s->failed_pc=0x0c0c7310u; return 0; }
r[17]=(r[17]&~1u)|(((r[3]&r[9])==0)!=0);
goto P_0c0c7312;
P_0c0c7312: /* original 8904, guest PC 0x0c0c7312 */
if(!s->budget--) { s->failed_pc=0x0c0c7312u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0c731e; }
goto P_0c0c7314;
P_0c0c7314: /* original 64c3, guest PC 0x0c0c7314 */
if(!s->budget--) { s->failed_pc=0x0c0c7314u; return 0; }
r[4]=r[12];
goto P_0c0c7316;
P_0c0c7316: /* original 4a0b, guest PC 0x0c0c7316 */
if(!s->budget--) { s->failed_pc=0x0c0c7316u; return 0; }
target=r[10];
r[16]=code_base|0x0c0c731au;
r[4]+=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0c731au) { target=s->pc; goto dispatch; }
goto P_0c0c731a;
P_0c0c7318: /* original 7401, guest PC 0x0c0c7318 */
if(!s->budget--) { s->failed_pc=0x0c0c7318u; return 0; }
r[4]+=0x00000001u;
goto P_0c0c731a;
P_0c0c731a: /* original 640c, guest PC 0x0c0c731a */
if(!s->budget--) { s->failed_pc=0x0c0c731au; return 0; }
r[4]=r[0]&255u;
goto P_0c0c731c;
P_0c0c731c: /* original 1e4f, guest PC 0x0c0c731c */
if(!s->budget--) { s->failed_pc=0x0c0c731cu; return 0; }
write(ram,r[14]+60,r[4],4);
goto P_0c0c731e;
P_0c0c731e: /* original 942d, guest PC 0x0c0c731e */
if(!s->budget--) { s->failed_pc=0x0c0c731eu; return 0; }
r[4]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c737cu,2);
goto P_0c0c7320;
P_0c0c7320: /* original 63f2, guest PC 0x0c0c7320 */
if(!s->budget--) { s->failed_pc=0x0c0c7320u; return 0; }
tmp=read(ram,r[15],4);
r[3]=tmp;
goto P_0c0c7322;
P_0c0c7322: /* original 34ec, guest PC 0x0c0c7322 */
if(!s->budget--) { s->failed_pc=0x0c0c7322u; return 0; }
r[4]+=r[14];
goto P_0c0c7324;
P_0c0c7324: /* original dd19, guest PC 0x0c0c7324 */
if(!s->budget--) { s->failed_pc=0x0c0c7324u; return 0; }
r[13]=read(ram,0x0c0c738cu,4);
goto P_0c0c7326;
P_0c0c7326: /* original 74ff, guest PC 0x0c0c7326 */
if(!s->budget--) { s->failed_pc=0x0c0c7326u; return 0; }
r[4]+=0xffffffffu;
goto P_0c0c7328;
P_0c0c7328: /* original d719, guest PC 0x0c0c7328 */
if(!s->budget--) { s->failed_pc=0x0c0c7328u; return 0; }
r[7]=read(ram,0x0c0c7390u,4);
goto P_0c0c732a;
P_0c0c732a: /* original 343c, guest PC 0x0c0c732a */
if(!s->budget--) { s->failed_pc=0x0c0c732au; return 0; }
r[4]+=r[3];
goto P_0c0c732c;
P_0c0c732c: /* original 63b3, guest PC 0x0c0c732c */
if(!s->budget--) { s->failed_pc=0x0c0c732cu; return 0; }
r[3]=r[11];
goto P_0c0c732e;
P_0c0c732e: /* original 6440, guest PC 0x0c0c732e */
if(!s->budget--) { s->failed_pc=0x0c0c732eu; return 0; }
tmp=(uint32_t)(int32_t)(int8_t)read(ram,r[4],1);
r[4]=tmp;
goto P_0c0c7330;
P_0c0c7330: /* original 73fe, guest PC 0x0c0c7330 */
if(!s->budget--) { s->failed_pc=0x0c0c7330u; return 0; }
r[3]+=0xfffffffeu;
goto P_0c0c7332;
P_0c0c7332: /* original 7bff, guest PC 0x0c0c7332 */
if(!s->budget--) { s->failed_pc=0x0c0c7332u; return 0; }
r[11]+=0xffffffffu;
goto P_0c0c7334;
P_0c0c7334: /* original 644c, guest PC 0x0c0c7334 */
if(!s->budget--) { s->failed_pc=0x0c0c7334u; return 0; }
r[4]=r[4]&255u;
goto P_0c0c7336;
P_0c0c7336: /* original 6643, guest PC 0x0c0c7336 */
if(!s->budget--) { s->failed_pc=0x0c0c7336u; return 0; }
r[6]=r[4];
goto P_0c0c7338;
P_0c0c7338: /* original 4600, guest PC 0x0c0c7338 */
if(!s->budget--) { s->failed_pc=0x0c0c7338u; return 0; }
r[17]=(r[17]&~1u)|((r[6]>>31)!=0);
r[6]<<=1;
goto P_0c0c733a;
P_0c0c733a: /* original 3d6c, guest PC 0x0c0c733a */
if(!s->budget--) { s->failed_pc=0x0c0c733au; return 0; }
r[13]+=r[6];
goto P_0c0c733c;
P_0c0c733c: /* original 6dd0, guest PC 0x0c0c733c */
if(!s->budget--) { s->failed_pc=0x0c0c733cu; return 0; }
tmp=(uint32_t)(int32_t)(int8_t)read(ram,r[13],1);
r[13]=tmp;
goto P_0c0c733e;
P_0c0c733e: /* original 2732, guest PC 0x0c0c733e */
if(!s->budget--) { s->failed_pc=0x0c0c733eu; return 0; }
write(ram,r[7],r[3],4);
goto P_0c0c7340;
P_0c0c7340: /* original 6ddc, guest PC 0x0c0c7340 */
if(!s->budget--) { s->failed_pc=0x0c0c7340u; return 0; }
r[13]=r[13]&255u;
goto P_0c0c7342;
P_0c0c7342: /* original 2fb2, guest PC 0x0c0c7342 */
if(!s->budget--) { s->failed_pc=0x0c0c7342u; return 0; }
write(ram,r[15],r[11],4);
goto P_0c0c7344;
P_0c0c7344: /* original 17b1, guest PC 0x0c0c7344 */
if(!s->budget--) { s->failed_pc=0x0c0c7344u; return 0; }
write(ram,r[7]+4,r[11],4);
goto P_0c0c7346;
P_0c0c7346: /* original d613, guest PC 0x0c0c7346 */
if(!s->budget--) { s->failed_pc=0x0c0c7346u; return 0; }
r[6]=read(ram,0x0c0c7394u,4);
goto P_0c0c7348;
P_0c0c7348: /* original 6372, guest PC 0x0c0c7348 */
if(!s->budget--) { s->failed_pc=0x0c0c7348u; return 0; }
tmp=read(ram,r[7],4);
r[3]=tmp;
goto P_0c0c734a;
P_0c0c734a: /* original 5565, guest PC 0x0c0c734a */
if(!s->budget--) { s->failed_pc=0x0c0c734au; return 0; }
r[5]=read(ram,r[6]+20,4);
goto P_0c0c734c;
P_0c0c734c: /* original 5664, guest PC 0x0c0c734c */
if(!s->budget--) { s->failed_pc=0x0c0c734cu; return 0; }
r[6]=read(ram,r[6]+16,4);
goto P_0c0c734e;
P_0c0c734e: /* original 2338, guest PC 0x0c0c734e */
if(!s->budget--) { s->failed_pc=0x0c0c734eu; return 0; }
r[17]=(r[17]&~1u)|(((r[3]&r[3])==0)!=0);
goto P_0c0c7350;
P_0c0c7350: /* original 8d22, guest PC 0x0c0c7350 */
if(!s->budget--) { s->failed_pc=0x0c0c7350u; return 0; }
cond=r[17]&1u;
r[12]=r[4];
if(cond) { goto P_0c0c7398; }
goto P_0c0c7354;
P_0c0c7352: /* original 6c43, guest PC 0x0c0c7352 */
if(!s->budget--) { s->failed_pc=0x0c0c7352u; return 0; }
r[12]=r[4];
goto P_0c0c7354;
P_0c0c7354: /* original 1f51, guest PC 0x0c0c7354 */
if(!s->budget--) { s->failed_pc=0x0c0c7354u; return 0; }
write(ram,r[15]+4,r[5],4);
goto P_0c0c7356;
P_0c0c7356: /* original e060, guest PC 0x0c0c7356 */
if(!s->budget--) { s->failed_pc=0x0c0c7356u; return 0; }
r[0]=0x00000060u;
goto P_0c0c7358;
P_0c0c7358: /* original 6563, guest PC 0x0c0c7358 */
if(!s->budget--) { s->failed_pc=0x0c0c7358u; return 0; }
r[5]=r[6];
goto P_0c0c735a;
P_0c0c735a: /* original 0b5c, guest PC 0x0c0c735a */
if(!s->budget--) { s->failed_pc=0x0c0c735au; return 0; }
r[11]=(uint32_t)(int32_t)(int8_t)read(ram,r[5]+r[0],1);
goto P_0c0c735c;
P_0c0c735c: /* original e30d, guest PC 0x0c0c735c */
if(!s->budget--) { s->failed_pc=0x0c0c735cu; return 0; }
r[3]=0x0000000du;
goto P_0c0c735e;
P_0c0c735e: /* original 56f1, guest PC 0x0c0c735e */
if(!s->budget--) { s->failed_pc=0x0c0c735eu; return 0; }
r[6]=read(ram,r[15]+4,4);
goto P_0c0c7360;
P_0c0c7360: /* original 6bbc, guest PC 0x0c0c7360 */
if(!s->budget--) { s->failed_pc=0x0c0c7360u; return 0; }
r[11]=r[11]&255u;
goto P_0c0c7362;
P_0c0c7362: /* original 3b32, guest PC 0x0c0c7362 */
if(!s->budget--) { s->failed_pc=0x0c0c7362u; return 0; }
r[17]=(r[17]&~1u)|((r[11]>=r[3])!=0);
goto P_0c0c7364;
P_0c0c7364: /* original 8900, guest PC 0x0c0c7364 */
if(!s->budget--) { s->failed_pc=0x0c0c7364u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0c7368; }
goto P_0c0c7366;
P_0c0c7366: /* original 740d, guest PC 0x0c0c7366 */
if(!s->budget--) { s->failed_pc=0x0c0c7366u; return 0; }
r[4]+=0x0000000du;
goto P_0c0c7368;
P_0c0c7368: /* original 34b0, guest PC 0x0c0c7368 */
if(!s->budget--) { s->failed_pc=0x0c0c7368u; return 0; }
r[17]=(r[17]&~1u)|((r[4]==r[11])!=0);
goto P_0c0c736a;
P_0c0c736a: /* original 8b00, guest PC 0x0c0c736a */
if(!s->budget--) { s->failed_pc=0x0c0c736au; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0c736e; }
goto P_0c0c736c;
P_0c0c736c: /* original 74f3, guest PC 0x0c0c736c */
if(!s->budget--) { s->failed_pc=0x0c0c736cu; return 0; }
r[4]+=0xfffffff3u;
goto P_0c0c736e;
P_0c0c736e: /* original 5371, guest PC 0x0c0c736e */
if(!s->budget--) { s->failed_pc=0x0c0c736eu; return 0; }
r[3]=read(ram,r[7]+4,4);
goto P_0c0c7370;
P_0c0c7370: /* original 2338, guest PC 0x0c0c7370 */
if(!s->budget--) { s->failed_pc=0x0c0c7370u; return 0; }
r[17]=(r[17]&~1u)|(((r[3]&r[3])==0)!=0);
goto P_0c0c7372;
P_0c0c7372: /* original 8901, guest PC 0x0c0c7372 */
if(!s->budget--) { s->failed_pc=0x0c0c7372u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0c7378; }
goto P_0c0c7374;
P_0c0c7374: /* original a083, guest PC 0x0c0c7374 */
if(!s->budget--) { s->failed_pc=0x0c0c7374u; return 0; }
goto P_0c0c747e;
P_0c0c7376: /* original 0009, guest PC 0x0c0c7376 */
if(!s->budget--) { s->failed_pc=0x0c0c7376u; return 0; }
goto P_0c0c7378;
P_0c0c7378: /* original a018, guest PC 0x0c0c7378 */
if(!s->budget--) { s->failed_pc=0x0c0c7378u; return 0; }
goto P_0c0c73ac;
P_0c0c737a: /* original 0009, guest PC 0x0c0c737a */
if(!s->budget--) { s->failed_pc=0x0c0c737au; return 0; }
if(!vf3_matrix_family(0x0c0c737cu,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c0c737cu; return 0; } return 1;
P_0c0c7398: /* original e060, guest PC 0x0c0c7398 */
if(!s->budget--) { s->failed_pc=0x0c0c7398u; return 0; }
r[0]=0x00000060u;
goto P_0c0c739a;
P_0c0c739a: /* original 075c, guest PC 0x0c0c739a */
if(!s->budget--) { s->failed_pc=0x0c0c739au; return 0; }
r[7]=(uint32_t)(int32_t)(int8_t)read(ram,r[5]+r[0],1);
goto P_0c0c739c;
P_0c0c739c: /* original e30d, guest PC 0x0c0c739c */
if(!s->budget--) { s->failed_pc=0x0c0c739cu; return 0; }
r[3]=0x0000000du;
goto P_0c0c739e;
P_0c0c739e: /* original 677c, guest PC 0x0c0c739e */
if(!s->budget--) { s->failed_pc=0x0c0c739eu; return 0; }
r[7]=r[7]&255u;
goto P_0c0c73a0;
P_0c0c73a0: /* original 3732, guest PC 0x0c0c73a0 */
if(!s->budget--) { s->failed_pc=0x0c0c73a0u; return 0; }
r[17]=(r[17]&~1u)|((r[7]>=r[3])!=0);
goto P_0c0c73a2;
P_0c0c73a2: /* original 8900, guest PC 0x0c0c73a2 */
if(!s->budget--) { s->failed_pc=0x0c0c73a2u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0c73a6; }
goto P_0c0c73a4;
P_0c0c73a4: /* original 740d, guest PC 0x0c0c73a4 */
if(!s->budget--) { s->failed_pc=0x0c0c73a4u; return 0; }
r[4]+=0x0000000du;
goto P_0c0c73a6;
P_0c0c73a6: /* original 3470, guest PC 0x0c0c73a6 */
if(!s->budget--) { s->failed_pc=0x0c0c73a6u; return 0; }
r[17]=(r[17]&~1u)|((r[4]==r[7])!=0);
goto P_0c0c73a8;
P_0c0c73a8: /* original 8b00, guest PC 0x0c0c73a8 */
if(!s->budget--) { s->failed_pc=0x0c0c73a8u; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0c73ac; }
goto P_0c0c73aa;
P_0c0c73aa: /* original 740d, guest PC 0x0c0c73aa */
if(!s->budget--) { s->failed_pc=0x0c0c73aau; return 0; }
r[4]+=0x0000000du;
goto P_0c0c73ac;
P_0c0c73ac: /* original e060, guest PC 0x0c0c73ac */
if(!s->budget--) { s->failed_pc=0x0c0c73acu; return 0; }
r[0]=0x00000060u;
goto P_0c0c73ae;
P_0c0c73ae: /* original 0644, guest PC 0x0c0c73ae */
if(!s->budget--) { s->failed_pc=0x0c0c73aeu; return 0; }
write(ram,r[6]+r[0],r[4],1);
goto P_0c0c73b0;
P_0c0c73b0: /* original e061, guest PC 0x0c0c73b0 */
if(!s->budget--) { s->failed_pc=0x0c0c73b0u; return 0; }
r[0]=0x00000061u;
goto P_0c0c73b2;
P_0c0c73b2: /* original 06c4, guest PC 0x0c0c73b2 */
if(!s->budget--) { s->failed_pc=0x0c0c73b2u; return 0; }
write(ram,r[6]+r[0],r[12],1);
goto P_0c0c73b4;
P_0c0c73b4: /* original 53e2, guest PC 0x0c0c73b4 */
if(!s->budget--) { s->failed_pc=0x0c0c73b4u; return 0; }
r[3]=read(ram,r[14]+8,4);
goto P_0c0c73b6;
P_0c0c73b6: /* original 2398, guest PC 0x0c0c73b6 */
if(!s->budget--) { s->failed_pc=0x0c0c73b6u; return 0; }
r[17]=(r[17]&~1u)|(((r[3]&r[9])==0)!=0);
goto P_0c0c73b8;
P_0c0c73b8: /* original 8d06, guest PC 0x0c0c73b8 */
if(!s->budget--) { s->failed_pc=0x0c0c73b8u; return 0; }
cond=r[17]&1u;
r[0]=r[12];
if(cond) { goto P_0c0c73c8; }
goto P_0c0c73bc;
P_0c0c73ba: /* original 60c3, guest PC 0x0c0c73ba */
if(!s->budget--) { s->failed_pc=0x0c0c73bau; return 0; }
r[0]=r[12];
goto P_0c0c73bc;
P_0c0c73bc: /* original 926a, guest PC 0x0c0c73bc */
if(!s->budget--) { s->failed_pc=0x0c0c73bcu; return 0; }
r[2]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c7494u,2);
goto P_0c0c73be;
P_0c0c73be: /* original 32ec, guest PC 0x0c0c73be */
if(!s->budget--) { s->failed_pc=0x0c0c73beu; return 0; }
r[2]+=r[14];
goto P_0c0c73c0;
P_0c0c73c0: /* original 32cc, guest PC 0x0c0c73c0 */
if(!s->budget--) { s->failed_pc=0x0c0c73c0u; return 0; }
r[2]+=r[12];
goto P_0c0c73c2;
P_0c0c73c2: /* original 6320, guest PC 0x0c0c73c2 */
if(!s->budget--) { s->failed_pc=0x0c0c73c2u; return 0; }
tmp=(uint32_t)(int32_t)(int8_t)read(ram,r[2],1);
r[3]=tmp;
goto P_0c0c73c4;
P_0c0c73c4: /* original 7301, guest PC 0x0c0c73c4 */
if(!s->budget--) { s->failed_pc=0x0c0c73c4u; return 0; }
r[3]+=0x00000001u;
goto P_0c0c73c6;
P_0c0c73c6: /* original 2230, guest PC 0x0c0c73c6 */
if(!s->budget--) { s->failed_pc=0x0c0c73c6u; return 0; }
write(ram,r[2],r[3],1);
goto P_0c0c73c8;
P_0c0c73c8: /* original 8809, guest PC 0x0c0c73c8 */
if(!s->budget--) { s->failed_pc=0x0c0c73c8u; return 0; }
r[17]=(r[17]&~1u)|((r[0]==0x00000009u)!=0);
goto P_0c0c73ca;
P_0c0c73ca: /* original 8b58, guest PC 0x0c0c73ca */
if(!s->budget--) { s->failed_pc=0x0c0c73cau; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0c747e; }
goto P_0c0c73cc;
P_0c0c73cc: /* original 9063, guest PC 0x0c0c73cc */
if(!s->budget--) { s->failed_pc=0x0c0c73ccu; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c7496u,2);
goto P_0c0c73ce;
P_0c0c73ce: /* original e202, guest PC 0x0c0c73ce */
if(!s->budget--) { s->failed_pc=0x0c0c73ceu; return 0; }
r[2]=0x00000002u;
goto P_0c0c73d0;
P_0c0c73d0: /* original 0e24, guest PC 0x0c0c73d0 */
if(!s->budget--) { s->failed_pc=0x0c0c73d0u; return 0; }
write(ram,r[14]+r[0],r[2],1);
goto P_0c0c73d2;
P_0c0c73d2: /* original 53e2, guest PC 0x0c0c73d2 */
if(!s->budget--) { s->failed_pc=0x0c0c73d2u; return 0; }
r[3]=read(ram,r[14]+8,4);
goto P_0c0c73d4;
P_0c0c73d4: /* original 2938, guest PC 0x0c0c73d4 */
if(!s->budget--) { s->failed_pc=0x0c0c73d4u; return 0; }
r[17]=(r[17]&~1u)|(((r[9]&r[3])==0)!=0);
goto P_0c0c73d6;
P_0c0c73d6: /* original 892a, guest PC 0x0c0c73d6 */
if(!s->budget--) { s->failed_pc=0x0c0c73d6u; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0c742e; }
goto P_0c0c73d8;
P_0c0c73d8: /* original 64f2, guest PC 0x0c0c73d8 */
if(!s->budget--) { s->failed_pc=0x0c0c73d8u; return 0; }
tmp=read(ram,r[15],4);
r[4]=tmp;
goto P_0c0c73da;
P_0c0c73da: /* original 965d, guest PC 0x0c0c73da */
if(!s->budget--) { s->failed_pc=0x0c0c73dau; return 0; }
r[6]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c7498u,2);
goto P_0c0c73dc;
P_0c0c73dc: /* original 6343, guest PC 0x0c0c73dc */
if(!s->budget--) { s->failed_pc=0x0c0c73dcu; return 0; }
r[3]=r[4];
goto P_0c0c73de;
P_0c0c73de: /* original 905c, guest PC 0x0c0c73de */
if(!s->budget--) { s->failed_pc=0x0c0c73deu; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c749au,2);
goto P_0c0c73e0;
P_0c0c73e0: /* original 4408, guest PC 0x0c0c73e0 */
if(!s->budget--) { s->failed_pc=0x0c0c73e0u; return 0; }
r[4]<<=2;
goto P_0c0c73e2;
P_0c0c73e2: /* original 343c, guest PC 0x0c0c73e2 */
if(!s->budget--) { s->failed_pc=0x0c0c73e2u; return 0; }
r[4]+=r[3];
goto P_0c0c73e4;
P_0c0c73e4: /* original 03ec, guest PC 0x0c0c73e4 */
if(!s->budget--) { s->failed_pc=0x0c0c73e4u; return 0; }
r[3]=(uint32_t)(int32_t)(int8_t)read(ram,r[14]+r[0],1);
goto P_0c0c73e6;
P_0c0c73e6: /* original 36ec, guest PC 0x0c0c73e6 */
if(!s->budget--) { s->failed_pc=0x0c0c73e6u; return 0; }
r[6]+=r[14];
goto P_0c0c73e8;
P_0c0c73e8: /* original 364c, guest PC 0x0c0c73e8 */
if(!s->budget--) { s->failed_pc=0x0c0c73e8u; return 0; }
r[6]+=r[4];
goto P_0c0c73ea;
P_0c0c73ea: /* original 2f32, guest PC 0x0c0c73ea */
if(!s->budget--) { s->failed_pc=0x0c0c73eau; return 0; }
write(ram,r[15],r[3],4);
goto P_0c0c73ec;
P_0c0c73ec: /* original d72c, guest PC 0x0c0c73ec */
if(!s->budget--) { s->failed_pc=0x0c0c73ecu; return 0; }
r[7]=read(ram,0x0c0c74a0u,4);
goto P_0c0c73ee;
P_0c0c73ee: /* original ee0a, guest PC 0x0c0c73ee */
if(!s->budget--) { s->failed_pc=0x0c0c73eeu; return 0; }
r[14]=0x0000000au;
goto P_0c0c73f0;
P_0c0c73f0: /* original e400, guest PC 0x0c0c73f0 */
if(!s->budget--) { s->failed_pc=0x0c0c73f0u; return 0; }
r[4]=0x00000000u;
goto P_0c0c73f2;
P_0c0c73f2: /* original 6563, guest PC 0x0c0c73f2 */
if(!s->budget--) { s->failed_pc=0x0c0c73f2u; return 0; }
r[5]=r[6];
goto P_0c0c73f4;
P_0c0c73f4: /* original 354c, guest PC 0x0c0c73f4 */
if(!s->budget--) { s->failed_pc=0x0c0c73f4u; return 0; }
r[5]+=r[4];
goto P_0c0c73f6;
P_0c0c73f6: /* original 6550, guest PC 0x0c0c73f6 */
if(!s->budget--) { s->failed_pc=0x0c0c73f6u; return 0; }
tmp=(uint32_t)(int32_t)(int8_t)read(ram,r[5],1);
r[5]=tmp;
goto P_0c0c73f8;
P_0c0c73f8: /* original 655c, guest PC 0x0c0c73f8 */
if(!s->budget--) { s->failed_pc=0x0c0c73f8u; return 0; }
r[5]=r[5]&255u;
goto P_0c0c73fa;
P_0c0c73fa: /* original 357c, guest PC 0x0c0c73fa */
if(!s->budget--) { s->failed_pc=0x0c0c73fau; return 0; }
r[5]+=r[7];
goto P_0c0c73fc;
P_0c0c73fc: /* original 6550, guest PC 0x0c0c73fc */
if(!s->budget--) { s->failed_pc=0x0c0c73fcu; return 0; }
tmp=(uint32_t)(int32_t)(int8_t)read(ram,r[5],1);
r[5]=tmp;
goto P_0c0c73fe;
P_0c0c73fe: /* original 655c, guest PC 0x0c0c73fe */
if(!s->budget--) { s->failed_pc=0x0c0c73feu; return 0; }
r[5]=r[5]&255u;
goto P_0c0c7400;
P_0c0c7400: /* original 3e56, guest PC 0x0c0c7400 */
if(!s->budget--) { s->failed_pc=0x0c0c7400u; return 0; }
r[17]=(r[17]&~1u)|((r[14]>r[5])!=0);
goto P_0c0c7402;
P_0c0c7402: /* original 8f01, guest PC 0x0c0c7402 */
if(!s->budget--) { s->failed_pc=0x0c0c7402u; return 0; }
cond=r[17]&1u;
r[4]+=0x00000001u;
if(!cond) { goto P_0c0c7408; }
goto P_0c0c7406;
P_0c0c7404: /* original 7401, guest PC 0x0c0c7404 */
if(!s->budget--) { s->failed_pc=0x0c0c7404u; return 0; }
r[4]+=0x00000001u;
goto P_0c0c7406;
P_0c0c7406: /* original 6e53, guest PC 0x0c0c7406 */
if(!s->budget--) { s->failed_pc=0x0c0c7406u; return 0; }
r[14]=r[5];
goto P_0c0c7408;
P_0c0c7408: /* original 63f2, guest PC 0x0c0c7408 */
if(!s->budget--) { s->failed_pc=0x0c0c7408u; return 0; }
tmp=read(ram,r[15],4);
r[3]=tmp;
goto P_0c0c740a;
P_0c0c740a: /* original 3346, guest PC 0x0c0c740a */
if(!s->budget--) { s->failed_pc=0x0c0c740au; return 0; }
r[17]=(r[17]&~1u)|((r[3]>r[4])!=0);
goto P_0c0c740c;
P_0c0c740c: /* original 89f1, guest PC 0x0c0c740c */
if(!s->budget--) { s->failed_pc=0x0c0c740cu; return 0; }
cond=r[17]&1u;
if(cond) { goto P_0c0c73f2; }
goto P_0c0c740e;
P_0c0c740e: /* original d225, guest PC 0x0c0c740e */
if(!s->budget--) { s->failed_pc=0x0c0c740eu; return 0; }
r[2]=read(ram,0x0c0c74a4u,4);
goto P_0c0c7410;
P_0c0c7410: /* original 420b, guest PC 0x0c0c7410 */
if(!s->budget--) { s->failed_pc=0x0c0c7410u; return 0; }
target=r[2];
r[16]=code_base|0x0c0c7414u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0c7414u) { target=s->pc; goto dispatch; }
goto P_0c0c7414;
P_0c0c7412: /* original 0009, guest PC 0x0c0c7412 */
if(!s->budget--) { s->failed_pc=0x0c0c7412u; return 0; }
goto P_0c0c7414;
P_0c0c7414: /* original d324, guest PC 0x0c0c7414 */
if(!s->budget--) { s->failed_pc=0x0c0c7414u; return 0; }
r[3]=read(ram,0x0c0c74a8u,4);
goto P_0c0c7416;
P_0c0c7416: /* original 6103, guest PC 0x0c0c7416 */
if(!s->budget--) { s->failed_pc=0x0c0c7416u; return 0; }
r[1]=r[0];
goto P_0c0c7418;
P_0c0c7418: /* original 6403, guest PC 0x0c0c7418 */
if(!s->budget--) { s->failed_pc=0x0c0c7418u; return 0; }
r[4]=r[0];
goto P_0c0c741a;
P_0c0c741a: /* original 430b, guest PC 0x0c0c741a */
if(!s->budget--) { s->failed_pc=0x0c0c741au; return 0; }
target=r[3];
r[16]=code_base|0x0c0c741eu;
r[0]=r[14];
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0c741eu) { target=s->pc; goto dispatch; }
goto P_0c0c741e;
P_0c0c741c: /* original 60e3, guest PC 0x0c0c741c */
if(!s->budget--) { s->failed_pc=0x0c0c741cu; return 0; }
r[0]=r[14];
goto P_0c0c741e;
P_0c0c741e: /* original 6503, guest PC 0x0c0c741e */
if(!s->budget--) { s->failed_pc=0x0c0c741eu; return 0; }
r[5]=r[0];
goto P_0c0c7420;
P_0c0c7420: /* original 05e7, guest PC 0x0c0c7420 */
if(!s->budget--) { s->failed_pc=0x0c0c7420u; return 0; }
r[19]=r[5]*r[14];
goto P_0c0c7422;
P_0c0c7422: /* original 051a, guest PC 0x0c0c7422 */
if(!s->budget--) { s->failed_pc=0x0c0c7422u; return 0; }
r[5]=r[19];
goto P_0c0c7424;
P_0c0c7424: /* original 3458, guest PC 0x0c0c7424 */
if(!s->budget--) { s->failed_pc=0x0c0c7424u; return 0; }
r[4]-=r[5];
goto P_0c0c7426;
P_0c0c7426: /* original d521, guest PC 0x0c0c7426 */
if(!s->budget--) { s->failed_pc=0x0c0c7426u; return 0; }
r[5]=read(ram,0x0c0c74acu,4);
goto P_0c0c7428;
P_0c0c7428: /* original 6d43, guest PC 0x0c0c7428 */
if(!s->budget--) { s->failed_pc=0x0c0c7428u; return 0; }
r[13]=r[4];
goto P_0c0c742a;
P_0c0c742a: /* original a00f, guest PC 0x0c0c742a */
if(!s->budget--) { s->failed_pc=0x0c0c742au; return 0; }
r[13]+=r[5];
goto P_0c0c744c;
P_0c0c742c: /* original 3d5c, guest PC 0x0c0c742c */
if(!s->budget--) { s->failed_pc=0x0c0c742cu; return 0; }
r[13]+=r[5];
goto P_0c0c742e;
P_0c0c742e: /* original e060, guest PC 0x0c0c742e */
if(!s->budget--) { s->failed_pc=0x0c0c742eu; return 0; }
r[0]=0x00000060u;
goto P_0c0c7430;
P_0c0c7430: /* original d21c, guest PC 0x0c0c7430 */
if(!s->budget--) { s->failed_pc=0x0c0c7430u; return 0; }
r[2]=read(ram,0x0c0c74a4u,4);
goto P_0c0c7432;
P_0c0c7432: /* original 045c, guest PC 0x0c0c7432 */
if(!s->budget--) { s->failed_pc=0x0c0c7432u; return 0; }
r[4]=(uint32_t)(int32_t)(int8_t)read(ram,r[5]+r[0],1);
goto P_0c0c7434;
P_0c0c7434: /* original d51e, guest PC 0x0c0c7434 */
if(!s->budget--) { s->failed_pc=0x0c0c7434u; return 0; }
r[5]=read(ram,0x0c0c74b0u,4);
goto P_0c0c7436;
P_0c0c7436: /* original 644c, guest PC 0x0c0c7436 */
if(!s->budget--) { s->failed_pc=0x0c0c7436u; return 0; }
r[4]=r[4]&255u;
goto P_0c0c7438;
P_0c0c7438: /* original 4408, guest PC 0x0c0c7438 */
if(!s->budget--) { s->failed_pc=0x0c0c7438u; return 0; }
r[4]<<=2;
goto P_0c0c743a;
P_0c0c743a: /* original 354c, guest PC 0x0c0c743a */
if(!s->budget--) { s->failed_pc=0x0c0c743au; return 0; }
r[5]+=r[4];
goto P_0c0c743c;
P_0c0c743c: /* original 6352, guest PC 0x0c0c743c */
if(!s->budget--) { s->failed_pc=0x0c0c743cu; return 0; }
tmp=read(ram,r[5],4);
r[3]=tmp;
goto P_0c0c743e;
P_0c0c743e: /* original 420b, guest PC 0x0c0c743e */
if(!s->budget--) { s->failed_pc=0x0c0c743eu; return 0; }
target=r[2];
r[16]=code_base|0x0c0c7442u;
write(ram,r[15],r[3],4);
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0c7442u) { target=s->pc; goto dispatch; }
goto P_0c0c7442;
P_0c0c7440: /* original 2f32, guest PC 0x0c0c7440 */
if(!s->budget--) { s->failed_pc=0x0c0c7440u; return 0; }
write(ram,r[15],r[3],4);
goto P_0c0c7442;
P_0c0c7442: /* original 6df2, guest PC 0x0c0c7442 */
if(!s->budget--) { s->failed_pc=0x0c0c7442u; return 0; }
tmp=read(ram,r[15],4);
r[13]=tmp;
goto P_0c0c7444;
P_0c0c7444: /* original e30f, guest PC 0x0c0c7444 */
if(!s->budget--) { s->failed_pc=0x0c0c7444u; return 0; }
r[3]=0x0000000fu;
goto P_0c0c7446;
P_0c0c7446: /* original 6403, guest PC 0x0c0c7446 */
if(!s->budget--) { s->failed_pc=0x0c0c7446u; return 0; }
r[4]=r[0];
goto P_0c0c7448;
P_0c0c7448: /* original 2439, guest PC 0x0c0c7448 */
if(!s->budget--) { s->failed_pc=0x0c0c7448u; return 0; }
r[4]&=r[3];
goto P_0c0c744a;
P_0c0c744a: /* original 3d4c, guest PC 0x0c0c744a */
if(!s->budget--) { s->failed_pc=0x0c0c744au; return 0; }
r[13]+=r[4];
goto P_0c0c744c;
P_0c0c744c: /* original 6dd0, guest PC 0x0c0c744c */
if(!s->budget--) { s->failed_pc=0x0c0c744cu; return 0; }
tmp=(uint32_t)(int32_t)(int8_t)read(ram,r[13],1);
r[13]=tmp;
goto P_0c0c744e;
P_0c0c744e: /* original a016, guest PC 0x0c0c744e */
if(!s->budget--) { s->failed_pc=0x0c0c744eu; return 0; }
r[13]=r[13]&255u;
goto P_0c0c747e;
P_0c0c7450: /* original 6ddc, guest PC 0x0c0c7450 */
if(!s->budget--) { s->failed_pc=0x0c0c7450u; return 0; }
r[13]=r[13]&255u;
goto P_0c0c7452;
P_0c0c7452: /* original 9023, guest PC 0x0c0c7452 */
if(!s->budget--) { s->failed_pc=0x0c0c7452u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c749cu,2);
goto P_0c0c7454;
P_0c0c7454: /* original ed0f, guest PC 0x0c0c7454 */
if(!s->budget--) { s->failed_pc=0x0c0c7454u; return 0; }
r[13]=0x0000000fu;
goto P_0c0c7456;
P_0c0c7456: /* original 04ee, guest PC 0x0c0c7456 */
if(!s->budget--) { s->failed_pc=0x0c0c7456u; return 0; }
r[4]=read(ram,r[14]+r[0],4);
goto P_0c0c7458;
P_0c0c7458: /* original 7401, guest PC 0x0c0c7458 */
if(!s->budget--) { s->failed_pc=0x0c0c7458u; return 0; }
r[4]+=0x00000001u;
goto P_0c0c745a;
P_0c0c745a: /* original 0e46, guest PC 0x0c0c745a */
if(!s->budget--) { s->failed_pc=0x0c0c745au; return 0; }
write(ram,r[14]+r[0],r[4],4);
goto P_0c0c745c;
P_0c0c745c: /* original 2d49, guest PC 0x0c0c745c */
if(!s->budget--) { s->failed_pc=0x0c0c745cu; return 0; }
r[13]&=r[4];
goto P_0c0c745e;
P_0c0c745e: /* original d015, guest PC 0x0c0c745e */
if(!s->budget--) { s->failed_pc=0x0c0c745eu; return 0; }
r[0]=read(ram,0x0c0c74b4u,4);
goto P_0c0c7460;
P_0c0c7460: /* original 64c3, guest PC 0x0c0c7460 */
if(!s->budget--) { s->failed_pc=0x0c0c7460u; return 0; }
r[4]=r[12];
goto P_0c0c7462;
P_0c0c7462: /* original 0ddc, guest PC 0x0c0c7462 */
if(!s->budget--) { s->failed_pc=0x0c0c7462u; return 0; }
r[13]=(uint32_t)(int32_t)(int8_t)read(ram,r[13]+r[0],1);
goto P_0c0c7464;
P_0c0c7464: /* original 4a0b, guest PC 0x0c0c7464 */
if(!s->budget--) { s->failed_pc=0x0c0c7464u; return 0; }
target=r[10];
r[16]=code_base|0x0c0c7468u;
r[4]+=0x00000001u;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0c7468u) { target=s->pc; goto dispatch; }
goto P_0c0c7468;
P_0c0c7466: /* original 7401, guest PC 0x0c0c7466 */
if(!s->budget--) { s->failed_pc=0x0c0c7466u; return 0; }
r[4]+=0x00000001u;
goto P_0c0c7468;
P_0c0c7468: /* original 640c, guest PC 0x0c0c7468 */
if(!s->budget--) { s->failed_pc=0x0c0c7468u; return 0; }
r[4]=r[0]&255u;
goto P_0c0c746a;
P_0c0c746a: /* original 1e4f, guest PC 0x0c0c746a */
if(!s->budget--) { s->failed_pc=0x0c0c746au; return 0; }
write(ram,r[14]+60,r[4],4);
goto P_0c0c746c;
P_0c0c746c: /* original 64c3, guest PC 0x0c0c746c */
if(!s->budget--) { s->failed_pc=0x0c0c746cu; return 0; }
r[4]=r[12];
goto P_0c0c746e;
P_0c0c746e: /* original 4a0b, guest PC 0x0c0c746e */
if(!s->budget--) { s->failed_pc=0x0c0c746eu; return 0; }
target=r[10];
r[16]=code_base|0x0c0c7472u;
r[4]+=0x0000000fu;
vf3_matrix_call_alias_pc=(target&0x1fffffffu); vf3_matrix_call_alias=(target&0xff000000u); if(!vf3_matrix_family(target,s,ram)) return 0; if((s->pc&0x1fffffffu)!=0x0c0c7472u) { target=s->pc; goto dispatch; }
goto P_0c0c7472;
P_0c0c7470: /* original 740f, guest PC 0x0c0c7470 */
if(!s->budget--) { s->failed_pc=0x0c0c7470u; return 0; }
r[4]+=0x0000000fu;
goto P_0c0c7472;
P_0c0c7472: /* original 640c, guest PC 0x0c0c7472 */
if(!s->budget--) { s->failed_pc=0x0c0c7472u; return 0; }
r[4]=r[0]&255u;
goto P_0c0c7474;
P_0c0c7474: /* original 2448, guest PC 0x0c0c7474 */
if(!s->budget--) { s->failed_pc=0x0c0c7474u; return 0; }
r[17]=(r[17]&~1u)|(((r[4]&r[4])==0)!=0);
goto P_0c0c7476;
P_0c0c7476: /* original 8b02, guest PC 0x0c0c7476 */
if(!s->budget--) { s->failed_pc=0x0c0c7476u; return 0; }
cond=r[17]&1u;
if(!cond) { goto P_0c0c747e; }
goto P_0c0c7478;
P_0c0c7478: /* original 9011, guest PC 0x0c0c7478 */
if(!s->budget--) { s->failed_pc=0x0c0c7478u; return 0; }
r[0]=(uint32_t)(int32_t)(int16_t)read(ram,0x0c0c749eu,2);
goto P_0c0c747a;
P_0c0c747a: /* original 0dec, guest PC 0x0c0c747a */
if(!s->budget--) { s->failed_pc=0x0c0c747au; return 0; }
r[13]=(uint32_t)(int32_t)(int8_t)read(ram,r[14]+r[0],1);
goto P_0c0c747c;
P_0c0c747c: /* original 6ddc, guest PC 0x0c0c747c */
if(!s->budget--) { s->failed_pc=0x0c0c747cu; return 0; }
r[13]=r[13]&255u;
goto P_0c0c747e;
P_0c0c747e: /* original 7f08, guest PC 0x0c0c747e */
if(!s->budget--) { s->failed_pc=0x0c0c747eu; return 0; }
r[15]+=0x00000008u;
goto P_0c0c7480;
P_0c0c7480: /* original 60d3, guest PC 0x0c0c7480 */
if(!s->budget--) { s->failed_pc=0x0c0c7480u; return 0; }
r[0]=r[13];
goto P_0c0c7482;
P_0c0c7482: /* original 4f16, guest PC 0x0c0c7482 */
if(!s->budget--) { s->failed_pc=0x0c0c7482u; return 0; }
r[19]=read(ram,r[15],4); r[15]+=4;
goto P_0c0c7484;
P_0c0c7484: /* original 4f26, guest PC 0x0c0c7484 */
if(!s->budget--) { s->failed_pc=0x0c0c7484u; return 0; }
r[16]=read(ram,r[15],4); r[15]+=4;
goto P_0c0c7486;
P_0c0c7486: /* original 69f6, guest PC 0x0c0c7486 */
if(!s->budget--) { s->failed_pc=0x0c0c7486u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[9]=tmp;
goto P_0c0c7488;
P_0c0c7488: /* original 6af6, guest PC 0x0c0c7488 */
if(!s->budget--) { s->failed_pc=0x0c0c7488u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[10]=tmp;
goto P_0c0c748a;
P_0c0c748a: /* original 6bf6, guest PC 0x0c0c748a */
if(!s->budget--) { s->failed_pc=0x0c0c748au; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[11]=tmp;
goto P_0c0c748c;
P_0c0c748c: /* original 6cf6, guest PC 0x0c0c748c */
if(!s->budget--) { s->failed_pc=0x0c0c748cu; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[12]=tmp;
goto P_0c0c748e;
P_0c0c748e: /* original 6df6, guest PC 0x0c0c748e */
if(!s->budget--) { s->failed_pc=0x0c0c748eu; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[13]=tmp;
goto P_0c0c7490;
P_0c0c7490: /* original 000b, guest PC 0x0c0c7490 */
if(!s->budget--) { s->failed_pc=0x0c0c7490u; return 0; }
target=r[16];
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
s->pc=target; return ram->oob==0;
P_0c0c7492: /* original 6ef6, guest PC 0x0c0c7492 */
if(!s->budget--) { s->failed_pc=0x0c0c7492u; return 0; }
tmp=read(ram,r[15],4);
r[15]+=4;
r[14]=tmp;
if(!vf3_matrix_family(0x0c0c7494u,s,ram)) { if(!s->lost_pc) s->lost_pc=0x0c0c7494u; return 0; } return 1;
unsupported: s->failed_pc=target; return 0;
}
static const uint32_t owned_pcs[]={
0x0c0c72d4u,0x0c0c72d6u,0x0c0c72d8u,0x0c0c72dau,0x0c0c72dcu,0x0c0c72deu,0x0c0c72e0u,0x0c0c72e2u,0x0c0c72e4u,0x0c0c72e6u,0x0c0c72e8u,0x0c0c72eau,0x0c0c72ecu,0x0c0c72eeu,0x0c0c72f0u,0x0c0c72f2u,
0x0c0c72f4u,0x0c0c72f6u,0x0c0c72f8u,0x0c0c72fau,0x0c0c72fcu,0x0c0c72feu,0x0c0c7300u,0x0c0c7302u,0x0c0c7304u,0x0c0c7306u,0x0c0c7308u,0x0c0c730au,0x0c0c730cu,0x0c0c730eu,0x0c0c7310u,0x0c0c7312u,
0x0c0c7314u,0x0c0c7316u,0x0c0c7318u,0x0c0c731au,0x0c0c731cu,0x0c0c731eu,0x0c0c7320u,0x0c0c7322u,0x0c0c7324u,0x0c0c7326u,0x0c0c7328u,0x0c0c732au,0x0c0c732cu,0x0c0c732eu,0x0c0c7330u,0x0c0c7332u,
0x0c0c7334u,0x0c0c7336u,0x0c0c7338u,0x0c0c733au,0x0c0c733cu,0x0c0c733eu,0x0c0c7340u,0x0c0c7342u,0x0c0c7344u,0x0c0c7346u,0x0c0c7348u,0x0c0c734au,0x0c0c734cu,0x0c0c734eu,0x0c0c7350u,0x0c0c7352u,
0x0c0c7354u,0x0c0c7356u,0x0c0c7358u,0x0c0c735au,0x0c0c735cu,0x0c0c735eu,0x0c0c7360u,0x0c0c7362u,0x0c0c7364u,0x0c0c7366u,0x0c0c7368u,0x0c0c736au,0x0c0c736cu,0x0c0c736eu,0x0c0c7370u,0x0c0c7372u,
0x0c0c7374u,0x0c0c7376u,0x0c0c7378u,0x0c0c737au,0x0c0c7398u,0x0c0c739au,0x0c0c739cu,0x0c0c739eu,0x0c0c73a0u,0x0c0c73a2u,0x0c0c73a4u,0x0c0c73a6u,0x0c0c73a8u,0x0c0c73aau,0x0c0c73acu,0x0c0c73aeu,
0x0c0c73b0u,0x0c0c73b2u,0x0c0c73b4u,0x0c0c73b6u,0x0c0c73b8u,0x0c0c73bau,0x0c0c73bcu,0x0c0c73beu,0x0c0c73c0u,0x0c0c73c2u,0x0c0c73c4u,0x0c0c73c6u,0x0c0c73c8u,0x0c0c73cau,0x0c0c73ccu,0x0c0c73ceu,
0x0c0c73d0u,0x0c0c73d2u,0x0c0c73d4u,0x0c0c73d6u,0x0c0c73d8u,0x0c0c73dau,0x0c0c73dcu,0x0c0c73deu,0x0c0c73e0u,0x0c0c73e2u,0x0c0c73e4u,0x0c0c73e6u,0x0c0c73e8u,0x0c0c73eau,0x0c0c73ecu,0x0c0c73eeu,
0x0c0c73f0u,0x0c0c73f2u,0x0c0c73f4u,0x0c0c73f6u,0x0c0c73f8u,0x0c0c73fau,0x0c0c73fcu,0x0c0c73feu,0x0c0c7400u,0x0c0c7402u,0x0c0c7404u,0x0c0c7406u,0x0c0c7408u,0x0c0c740au,0x0c0c740cu,0x0c0c740eu,
0x0c0c7410u,0x0c0c7412u,0x0c0c7414u,0x0c0c7416u,0x0c0c7418u,0x0c0c741au,0x0c0c741cu,0x0c0c741eu,0x0c0c7420u,0x0c0c7422u,0x0c0c7424u,0x0c0c7426u,0x0c0c7428u,0x0c0c742au,0x0c0c742cu,0x0c0c742eu,
0x0c0c7430u,0x0c0c7432u,0x0c0c7434u,0x0c0c7436u,0x0c0c7438u,0x0c0c743au,0x0c0c743cu,0x0c0c743eu,0x0c0c7440u,0x0c0c7442u,0x0c0c7444u,0x0c0c7446u,0x0c0c7448u,0x0c0c744au,0x0c0c744cu,0x0c0c744eu,
0x0c0c7450u,0x0c0c7452u,0x0c0c7454u,0x0c0c7456u,0x0c0c7458u,0x0c0c745au,0x0c0c745cu,0x0c0c745eu,0x0c0c7460u,0x0c0c7462u,0x0c0c7464u,0x0c0c7466u,0x0c0c7468u,0x0c0c746au,0x0c0c746cu,0x0c0c746eu,
0x0c0c7470u,0x0c0c7472u,0x0c0c7474u,0x0c0c7476u,0x0c0c7478u,0x0c0c747au,0x0c0c747cu,0x0c0c747eu,0x0c0c7480u,0x0c0c7482u,0x0c0c7484u,0x0c0c7486u,0x0c0c7488u,0x0c0c748au,0x0c0c748cu,0x0c0c748eu,
0x0c0c7490u,0x0c0c7492u,
};
static const uint32_t claim_pcs[]={
0x0c0c72d4u,0x0c0c72d6u,0x0c0c72d8u,0x0c0c72dau,0x0c0c72dcu,0x0c0c72deu,0x0c0c72e0u,
};
int vf3_arcade_setup_ref_contains(uint32_t pc) {
pc&=0x1fffffffu; unsigned lo=0,hi=sizeof(claim_pcs)/sizeof(claim_pcs[0]);
while(lo<hi) { unsigned mid=lo+(hi-lo)/2; if(claim_pcs[mid]<pc) lo=mid+1; else hi=mid; }
return lo<sizeof(claim_pcs)/sizeof(claim_pcs[0]) && claim_pcs[lo]==pc;
}
