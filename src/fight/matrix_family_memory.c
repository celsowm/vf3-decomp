/* The matrix family's memory view: the identity-mapped retail image, the
 * SH-4 store queues and the register-bank load/store/move operations.
 * The dispatch chain that drives the adapters is matrix_family.c. */
#include "fight/matrix_family_internal.h"

static struct { uint8_t *data; uint32_t len; int tried; } vf3_image;
static void vf3_load_image(void) {
    if(vf3_image.tried) return;
    vf3_image.tried=1;
    const char *path=getenv("VF3_IMAGE"); if(!path) path="extract/gamedata/1ST_READ.BIN";
    FILE *f=fopen(path,"rb");
    if(!f) return;
    fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET);
    if(n>0) {
        vf3_image.data=(uint8_t*)malloc((size_t)n);
        if(vf3_image.data && fread(vf3_image.data,1,(size_t)n,f)==(size_t)n)
            vf3_image.len=(uint32_t)n;
        else { free(vf3_image.data); vf3_image.data=NULL; }
    }
    fclose(f);
}
static uint32_t vf3_image_byte(uint32_t addr) {
    /* Identity-mapped retail image (docs/re/image_identity.md): serve bytes
     * of the loaded 1ST_READ window for reads the corpus windows truncated.
     * Runtime-writeable state beyond the image end is never served here. */
    if(!vf3_image.tried) vf3_load_image();
    if(vf3_image.data && addr>=0x0c010000u && addr-0x0c010000u<vf3_image.len)
        return vf3_image.data[addr-0x0c010000u];
    return 0x100u;  /* sentinel: not image-backed */
}
uint32_t vf3_matrix_read(const vf3_ram_map *ram,uint32_t addr,unsigned size) {
    uint32_t value=0;
    /* The address' region (bits 24-28) picks the window, the way the
     * reference's map does (core/hw/sh4/sh4_mem.cpp): area 0 (the BIOS ROM,
     * the flash, the SB and the PVR2's registers) is at 0x00|base, the RAM
     * (area 3) at 0x0C|base - so 0x8C000000 is the RAM's cached mirror and
     * NOT the PVR2's register file.  The PVR2's registers live in area 0
     * (0x005F8000..0x005F9FFF, mirrored at 0xA05F8000). */
    addr&=0x1FFFFFFFu;
    /* Area 3 mirrors the 16 MiB RAM four times across 0x0C..0x0F. */
    if(addr>=0x0c000000u && addr<0x10000000u)
        addr=0x0c000000u|(addr&0x00ffffffu);
    if((addr<0x0c000000u || addr>=0x0d000000u) && ram->device_read)
        return ram->device_read(ram->device_context,addr,size);
    for(unsigned j=0;j<size;++j) {
        int found=0;
        for(int i=0;i<ram->n;++i) if(addr+j>=ram->wins[i].base && addr+j-ram->wins[i].base<ram->wins[i].len) {
            value|=(uint32_t)ram->wins[i].data[addr+j-ram->wins[i].base]<<(8*j); found=1; break;
        }
        if(!found) {
            uint32_t b=vf3_image_byte(addr+j);
            if(b!=0x100u) { value|=b<<(8*j); continue; }
            if(!ram->oob && getenv("VF3_REPLAY_OOB"))
                fprintf(stderr,"uncaptured read: %08x/%u\n",addr,size);
            ++((vf3_ram_map*)ram)->oob;
        }
    }
    return value;
}
/* SH-4 store queues: 32-bit stores to 0xE0000000..0xE3FFFFFF fill SQ0/SQ1 (address bit 5);
 * PREF @Rn on such an address bursts the 32 bytes to (QACRn.AREA<<26)|(Rn&0x03FFFFE0), which
 * is how the game fills its geometry buffers and hands display lists to the TA. The stores
 * stay visible to the device hook so existing device logs are unchanged. */
static uint32_t vf3_sq_buf[2][8], vf3_sq_qacr[2];
/* test hook: clear both store queues and their QACRs (a replay starts every case from empty queues) */
void vf3_sq_reset(void) { memset(vf3_sq_buf,0,sizeof vf3_sq_buf); memset(vf3_sq_qacr,0,sizeof vf3_sq_qacr); }
int vf3_sq_model;
void (*vf3_ta_flush_hook)(const uint32_t *words, unsigned n);
void (*vf3_vram_hook)(uint32_t dest, uint32_t value);
void (*vf3_pvr_reg_hook)(uint32_t addr, uint32_t value);
uint32_t vf3_ta_flush_dest;
void vf3_matrix_pref(const vf3_ram_map *ram,uint32_t a) {
    unsigned n=(a>>5)&1u;
    if(!vf3_sq_model) return;
    /* chained ticks restart from a capture whose QACR predates the game's own retarget; TICK_QACR0/1 (the same
     * switches the oracle takes) pin the area so both sides burst to the same place */
    static int forced[2]={-2,-2};
    if(forced[n]==-2) { const char *e=getenv(n?"TICK_QACR1":"TICK_QACR0"); forced[n]=e?(int)(strtoul(e,0,0)&0x1Cu):-1; }
    uint32_t dest=((forced[n]>=0?(uint32_t)forced[n]:vf3_sq_qacr[n])<<24)|(a&0x03FFFFE0u);
    if(getenv("VF3_SQLOG")) fprintf(stderr,"sq%d flush %08x -> %08x  %08x %08x %08x %08x\n",
        n,a,dest,vf3_sq_buf[n][0],vf3_sq_buf[n][1],vf3_sq_buf[n][2],vf3_sq_buf[n][3]);
    /* The store queue writes through to the area the QACR selects.  Area 4
     * (0x10000000) is the TA's own area, and inside it the first 8 MB is the
     * polygon stream (the display commands), the next 8 MB is the YUV
     * converter and above that the VRAM.  Every other area is a plain write
     * through (area 1 is the VRAM).  Only the polygon stream is a display
     * command, so only that one is handed on; the VRAM is not modelled yet. */
    const unsigned area=(dest>>26)&7u;
    if(area==4u) {
        const uint32_t off=dest&0x01FFFFE0u;
        if(off<0x800000u) {
            vf3_ta_flush_dest=dest;
            if(vf3_ta_flush_hook) vf3_ta_flush_hook(vf3_sq_buf[n],8);
            return;
        }
        if(off<0x1000000u) return;   /* the YUV converter: not modelled */
        if(vf3_vram_hook) {          /* the texture memory, 64 bit view */
            for(unsigned i=0;i<8;++i) vf3_vram_hook(dest+4*i,vf3_sq_buf[n][i]);
            return;
        }
    } else if(area==1u && vf3_vram_hook) {   /* the texture memory, 32 bit view */
        for(unsigned i=0;i<8;++i) vf3_vram_hook(dest+4*i,vf3_sq_buf[n][i]);
        return;
    }
    for(unsigned i=0;i<8;++i) vf3_matrix_write(ram,dest+4*i,vf3_sq_buf[n][i],4);
}
void vf3_matrix_write(const vf3_ram_map *ram,uint32_t addr,uint32_t value,unsigned size) {
    if((addr&0xFC000000u)==0xE0000000u && size==4) {
        vf3_sq_buf[(addr>>5)&1u][(addr>>2)&7u]=value;
        if(getenv("VF3_SQLOG")) fprintf(stderr,"  sq store %08x = %08x\n",addr,value);
    }
    /* The PVR2's register file is in area 0 (0x005F8000..0x005F9FFF, mirrored
     * at 0xA05F8000); the 29 bit mask keeps both.  0x8C000000 is the RAM's
     * cached mirror, not a register view - see vf3_matrix_read. */
    addr&=0x1FFFFFFFu;
    {   /* VF3_WATCHW=<hex addr>[,<hex len>]: log the writes that land in a RAM range */
        static int init; static uint32_t lo, hi;
        if(!init) { init=1; const char *w=getenv("VF3_WATCHW"); if(w) { char *e; lo=(uint32_t)strtoul(w,&e,16)&0x1FFFFFFFu; hi=lo+(*e==',' ? (uint32_t)strtoul(e+1,NULL,16) : 4u); } }
        if(hi && addr>=lo && addr<hi) fprintf(stderr,"watchw %08x/%u = %08x%c",addr,size,value,10);
    }
    if(addr==0x1F000038u || addr==0x1F00003Cu) vf3_sq_qacr[(addr>>2)&1u]=value&0x1Cu;
    if(addr>=0x0c000000u && addr<0x10000000u)
        addr=0x0c000000u|(addr&0x00ffffffu);
    if((addr<0x0c000000u || addr>=0x0d000000u) && ram->device_write) {
        /* The SH-4 store narrows the value to the access size before the write
         * reaches the bus (WriteMemU8 takes a u8), and the oracle journals the
         * narrowed value.  The port has to narrow it the same way or a byte
         * store of a sign-extended register reads back as 0xffffffxx. */
        if(size==1) value&=0xffu; else if(size==2) value&=0xffffu;
        ram->device_write(ram->device_context,addr,size,value); return;
    }
    for(unsigned j=0;j<size;++j) {
        int found=0;
        for(int i=0;i<ram->n;++i) if(addr+j>=ram->wins[i].base && addr+j-ram->wins[i].base<ram->wins[i].len) {
            ram->wins[i].data[addr+j-ram->wins[i].base]=(uint8_t)(value>>(8*j)); found=1; break;
        }
        if(!found) {
            if(!ram->oob && getenv("VF3_REPLAY_OOB"))
                fprintf(stderr,"uncaptured write: %08x/%u=%08x\n",addr,size,value);
            ++((vf3_ram_map*)ram)->oob;
        }
    }
}
void vf3_matrix_swap(vf3_matrix_state*s) {
    for(unsigned i=0;i<16;++i) { uint32_t a=FR(i); FR(i)=XF(i); XF(i)=a; }
    FPSCR^=0x200000u; /* FR is bit 21; DN is bit 18 on the SH-4. */
}
void vf3_matrix_load(vf3_matrix_state*s,const vf3_ram_map*ram,unsigned reg,uint32_t addr) {
    uint32_t *p=bank(s,reg); unsigned n=width(s)/4;
    for(unsigned i=0;i<n;++i) p[i]=vf3_matrix_read(ram,addr+4*i,4);
}
void vf3_matrix_store(vf3_matrix_state*s,const vf3_ram_map*ram,unsigned reg,uint32_t addr) {
    uint32_t *p=bank(s,reg); unsigned n=width(s)/4;
    for(unsigned i=0;i<n;++i) vf3_matrix_write(ram,addr+4*i,p[i],4);
}
void vf3_matrix_move(vf3_matrix_state*s,unsigned dst,unsigned src) {
    uint32_t temp[2]; unsigned n=width(s);
    memcpy(temp,bank(s,src),n); memcpy(bank(s,dst),temp,n);
}
