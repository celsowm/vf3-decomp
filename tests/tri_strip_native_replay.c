/* Differential replay of the native triangle-strip walker (0x8C0568A0).
 *
 * The fixture uses a degenerate (area 0) triangle, which the walker drops
 * before the vertex writer - so the generated writer (275 blocks) is not
 * reached.  The store queue (0xE0000000) and QACR are served by the device
 * sinks; the final cursor lands at a->bank[3]. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable_fp.h"
#include "tri_strip.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C0568A0u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define BLOCK     0x0C210000u
#define VERTS     0x0C220000u
#define SINK      0x0C16B000u
#define STACK_TOP 0x0C108000u
#define FPSCR     0x00040001u

static void p32(unsigned char *g, uint32_t a, uint32_t v) { unsigned char *p=g+(a-BASE); p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24); }
static void p16(unsigned char *g, uint32_t a, uint16_t v) { unsigned char *p=g+(a-BASE); p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8); }
static void pf(unsigned char *g, uint32_t a, float f) { uint32_t u; memcpy(&u,&f,4); p32(g,a,u); }
static void load_image(unsigned char *buf) { FILE *f=fopen("extract/exe/1ST_READ.unsc.bin","rb"); if(!f){fprintf(stderr,"image absent\n");exit(2);} if(fread(buf+IMG_OFF,1,IMG_LEN,f)!=IMG_LEN){fprintf(stderr,"image short\n");exit(2);} fclose(f); }

static int stub_call(struct vf3_native_aim *a, uint32_t t, uint32_t r) { (void)a;(void)t;(void)r; return 1; }
static void dev_write(void *ctx, uint32_t addr, unsigned size, uint32_t value) { (void)ctx;(void)addr;(void)size;(void)value; }
static uint32_t dev_read(void *ctx, uint32_t addr, unsigned size) { (void)ctx;(void)size; if(addr==0xFF000038u||addr==0xFF00003Cu) return 0xE0000000u; return 0; }

static void setup(unsigned char *g)
{
    memset(g, 0, SIZE); load_image(g);
    p16(g, BLOCK+4, 1);                    /* one strip */
    p16(g, BLOCK+6, 3);                    /* strip count 3 */
    p16(g, BLOCK+8, 0);                    /* vertex 0 */
    p16(g, BLOCK+14, 1);                   /* vertex 1 */
    p16(g, BLOCK+20, 2);                   /* vertex 2 */
    p16(g, BLOCK+26, 0);                   /* terminator (next pcw = 0) */
    /* degenerate: all y=0 -> screen area 0 -> dropped */
    for (unsigned i=0;i<3;++i) { pf(g,VERTS+i*16+0,(float)i); pf(g,VERTS+i*16+4,0.0f); pf(g,VERTS+i*16+8,0.0f); pf(g,VERTS+i*16+12,1.0f); }
}

static int run(void)
{
    unsigned char *g=malloc(SIZE), *n=malloc(SIZE);
    if(!g||!n) exit(2);
    setup(g); memcpy(n,g,SIZE);
    vf3_ram_win w[1]={{0}}; w[0].base=BASE; w[0].len=SIZE; w[0].data=g;
    vf3_ram_map m={0}; m.wins=w; m.n=1; m.device_write=dev_write;
    vf3_matrix_state s; memset(&s,0,sizeof s);
    for(int i=0;i<16;++i) s.v[i]=0x12340000u+(uint32_t)i;
    s.v[4]=BLOCK; s.v[10]=0xFFFFFFFFu; s.v[12]=0xE0000000u; s.v[13]=VERTS;
    s.v[15]=STACK_TOP; s.v[16]=RETURN_PC; s.v[17]=0x60000000u; s.v[18]=FPSCR;
    s.bank[3]=SINK; s.bank_known=1; s.budget=4000000u;
    vf3_family_override=NULL;
    const int ok=vf3_matrix_family(ENTRY,&s,&m);
    if(!ok||m.oob){ fprintf(stderr,"guest failed (ok=%d oob=%u failed_pc=%08x)\n",ok,m.oob,s.failed_pc); free(g);free(n); return 1; }
    uint32_t guest_sink = (uint32_t)g[SINK-BASE] | ((uint32_t)g[SINK-BASE+1]<<8) | ((uint32_t)g[SINK-BASE+2]<<16) | ((uint32_t)g[SINK-BASE+3]<<24);

    memcpy(g,n,SIZE);
    vf3_native_aim a; memset(&a,0,sizeof a);
    a.ram=(float*)g; a.ram_base=BASE; a.ram_bytes=SIZE;
    for(int i=0;i<16;++i) a.r[i]=0x12340000u+(uint32_t)i;
    a.r[4]=BLOCK; a.r[10]=0xFFFFFFFFu; a.r[12]=0xE0000000u; a.r[13]=VERTS;
    a.r[15]=STACK_TOP; a.pr=a.r[16]=RETURN_PC; a.sr=0x60000000u; a.fpscr=FPSCR;
    a.bank[3]=SINK; a.call=stub_call; a.device_write=dev_write; a.device_read=dev_read;
    vf3_native_tri_strip(&a);

    int bad=0;
    for(int i=8;i<16;++i) if(a.r[i]!=s.v[i]){ if(bad<8) fprintf(stderr,"r%d %08x/%08x\n",i,a.r[i],s.v[i]); bad++; }
    if(a.pr!=RETURN_PC||s.pc!=RETURN_PC){ fprintf(stderr,"pc %08x/%08x\n",a.pr,s.pc); bad++; }
    { uint32_t nsv=(uint32_t)g[SINK-BASE] | ((uint32_t)g[SINK-BASE+1]<<8) | ((uint32_t)g[SINK-BASE+2]<<16) | ((uint32_t)g[SINK-BASE+3]<<24); if(nsv!=guest_sink){ if(bad<8) fprintf(stderr,"sink %08x/%08x\n",nsv,guest_sink); bad++; } }
    free(g);free(n);
    if(bad){ printf("tri_strip: FAIL (%d)\n",bad); return 1; }
    printf("tri_strip: match\n"); return 0;
}

int main(void){ int f=run(); if(f){printf("tri_strip: %d failed\n",f);return 1;} printf("tri_strip: all match\n"); return 0; }