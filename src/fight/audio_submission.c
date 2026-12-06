/* Submit an immutable mapped sound ID once per generation. Scene 3 checks
 * the configuration byte first. Actor style is a separate immutable lookup.
 * Posting and ARM command consumption are distinct operations. */
#include "fight/matrix_family.h"
#define R(n) s->v[(n)]
#ifdef VF3_AUDIO_BRIDGE
extern void vf3_audio_queue_step(vf3_matrix_state*,uint32_t);
#define STEP(pc) vf3_audio_queue_step(s,alias+(pc))
#define PHYS_STEP(pc) vf3_audio_queue_step(s,0x0c000000u+(pc))
#else
#define STEP(pc) ((void)0)
#define PHYS_STEP(pc) ((void)0)
#endif
#define RUNTIME_STEP(pc) do { \
    uint32_t vf3_step_base=((R(16)&0xe0000000u)|0x0c000000u); \
    if (!vf3_audio_runtime_step(s,vf3_step_base+(pc))) return 0; \
} while (0)
extern int vf3_audio_queue_at_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
extern int vf3_audio_queue_timed_at_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
static void condition(vf3_matrix_state *s,int value)
{ R(17)=(R(17)&~1u)|(value!=0); }
static void push(vf3_matrix_state *s,const vf3_ram_map *ram,uint32_t value)
{ R(15)-=4; vf3_matrix_write(ram,R(15),value,4); }
static uint32_t pop(vf3_matrix_state *s,const vf3_ram_map *ram)
{ uint32_t value=vf3_matrix_read(ram,R(15),4); R(15)+=4; return value; }

int vf3_audio_runtime_step(vf3_matrix_state *s,uint32_t guest_pc)
{
#ifdef VF3_AUDIO_BRIDGE
    vf3_audio_queue_step(s,guest_pc);
#endif
    if (!s->budget--) {
        s->failed_pc=guest_pc;
        return 0;
    }
    return 1;
}

static int mapped_id(vf3_matrix_state *s,const vf3_ram_map *ram,uint32_t alias)
{
    STEP(0x0c5dba); push(s,ram,R(14));
    STEP(0x0c5dbc); condition(s,(int32_t)R(4)>=0);
    STEP(0x0c5dbe); push(s,ram,R(16));
    STEP(0x0c5dc0); R(5)=0x0c1fd758;
    STEP(0x0c5dc2);
    if (!(R(17)&1u)) goto done;
    STEP(0x0c5dc4); R(2)=477;
    STEP(0x0c5dc6); condition(s,(int32_t)R(4)>=(int32_t)R(2));
    STEP(0x0c5dc8);
    if (R(17)&1u) goto done;
    STEP(0x0c5dca); R(0)=0x0c1025f0;
    STEP(0x0c5dcc); R(4)<<=2;
    STEP(0x0c5dce); R(14)=R(4);
    STEP(0x0c5dd0); R(3)=vf3_matrix_read(ram,R(0)+R(14),4);
    STEP(0x0c5dd2); condition(s,(int32_t)R(3)>=0);
    STEP(0x0c5dd4);
    if (!(R(17)&1u)) goto done;
    STEP(0x0c5dd6); R(4)=0x0c2cfa00;
    STEP(0x0c5dd8); R(0)=R(14);
    STEP(0x0c5dda); R(2)=vf3_matrix_read(ram,R(5),4);
    STEP(0x0c5ddc); R(3)=vf3_matrix_read(ram,R(4)+R(0),4);
    STEP(0x0c5dde); condition(s,R(3)==R(2));
    STEP(0x0c5de0);
    if (R(17)&1u) goto done;
    STEP(0x0c5de2); R(3)=vf3_matrix_read(ram,R(5),4);
    STEP(0x0c5de4); R(0)=R(14);
    STEP(0x0c5de6); vf3_matrix_write(ram,R(4)+R(0),R(3),4);
    STEP(0x0c5de8); R(3)=0x0c040f1e;
    STEP(0x0c5dea); R(0)=0x0c1025f0;
    STEP(0x0c5dec); R(16)=alias+0x0c5df0;
    STEP(0x0c5dee); R(4)=vf3_matrix_read(ram,R(0)+R(14),4);
    if (!vf3_audio_queue_at_c(s,ram,0x0c000000)) return 0;
done:
    STEP(0x0c5df0); R(16)=pop(s,ram);
    STEP(0x0c5df2);
    STEP(0x0c5df4); R(14)=pop(s,ram);
    s->pc=R(16); return ram->oob==0;
}

static int submission(vf3_matrix_state *s,const vf3_ram_map *ram,uint32_t alias)
{
    STEP(0x0c5d86); push(s,ram,R(16));
    STEP(0x0c5d88); R(15)-=8;
    STEP(0x0c5d8a); vf3_matrix_write(ram,R(15),R(4),4);
    STEP(0x0c5d8c); R(4)=0x0c29b864;
    STEP(0x0c5d8e); R(3)=0x0c11e504;
    STEP(0x0c5d90); vf3_matrix_write(ram,R(15)+4,R(3),4);
    STEP(0x0c5d92); R(0)=(uint32_t)(int32_t)(int8_t)vf3_matrix_read(ram,R(4)+8,1);
    STEP(0x0c5d94); R(0)&=255;
    STEP(0x0c5d96); condition(s,R(0)==3);
    STEP(0x0c5d98); int scene_three=R(17)&1u;
    STEP(0x0c5d9a); R(4)=R(0);
    if (scene_three) {
        STEP(0x0c5d9c); R(3)=0x0c0c66b8;
        STEP(0x0c5d9e); R(4)=vf3_matrix_read(ram,R(15)+4,4);
        STEP(0x0c5da0); R(16)=alias+0x0c5da4;
        STEP(0x0c5da2); R(4)+=3;
        PHYS_STEP(0x0c66b8);
        PHYS_STEP(0x0c66ba); R(0)=(uint32_t)(int32_t)(int8_t)vf3_matrix_read(ram,R(4),1);
        STEP(0x0c5da4); R(4)=R(0)&255;
        STEP(0x0c5da6); condition(s,R(4)==0);
        STEP(0x0c5da8);
        if (!(R(17)&1u)) {
            STEP(0x0c5db2); R(15)+=8;
            STEP(0x0c5db4); R(16)=pop(s,ram);
            STEP(0x0c5db6);
            STEP(0x0c5db8);
            s->pc=R(16); return ram->oob==0;
        }
    }
    STEP(0x0c5daa); R(4)=vf3_matrix_read(ram,R(15),4);
    STEP(0x0c5dac); R(15)+=8;
    STEP(0x0c5dae);
    STEP(0x0c5db0); R(16)=pop(s,ram);
    return mapped_id(s,ram,alias);
}

int vf3_audio_submission_c(vf3_matrix_state *s,const vf3_ram_map *ram)
{ return submission(s,ram,0x8c000000); }

int vf3_audio_submission_at_c(vf3_matrix_state *s,const vf3_ram_map *ram,uint32_t alias)
{ return submission(s,ram,alias); }

static int style(vf3_matrix_state *s,const vf3_ram_map *ram,uint32_t alias)
{
    STEP(0x0ca05c); R(0)=97;
    STEP(0x0ca05e); R(3)=(uint32_t)(int32_t)(int8_t)vf3_matrix_read(ram,R(4)+R(0),1);
    STEP(0x0ca060); R(0)=0x0c11331c;
    STEP(0x0ca062); R(3)&=255;
    STEP(0x0ca064); R(3)<<=2;
    STEP(0x0ca066); R(4)=vf3_matrix_read(ram,R(0)+R(3),4);
    STEP(0x0ca068); R(3)=0x0c0c5d86;
    STEP(0x0ca06a);
    STEP(0x0ca06c);
    return submission(s,ram,0x0c000000);
}

int vf3_audio_style_c(vf3_matrix_state *s,const vf3_ram_map *ram)
{ return style(s,ram,0x8c000000); }

int vf3_audio_style_at_c(vf3_matrix_state *s,const vf3_ram_map *ram,uint32_t alias)
{ return style(s,ram,alias); }

/* Runtime-loaded sound-driver helper at 0x0c04013c. Its body is not in the
 * identity image; this C mirror follows the captured RAM code: test the AICA
 * DMA status register and return that boolean in r0. */
int vf3_audio_dma_busy_c(vf3_matrix_state *s,const vf3_ram_map *ram)
{
    RUNTIME_STEP(0x04013c);
    R(2)=0xa0800098;
    RUNTIME_STEP(0x04013e);
    R(3)=vf3_matrix_read(ram,R(2),4);
    RUNTIME_STEP(0x040140);
    condition(s,R(3)!=0);
    RUNTIME_STEP(0x040142);
    if (R(17)&1u) {
        RUNTIME_STEP(0x040144); R(0)=1;
        RUNTIME_STEP(0x040146);
    } else {
        RUNTIME_STEP(0x04014a); R(0)=0;
        RUNTIME_STEP(0x04014c);
    }
    s->pc=R(16);
    return ram->oob==0;
}

/* Runtime-loaded channel eligibility check at 0x0c040154. Preserve its
 * 32-byte guest frame because the caller reuses this stack area for the
 * following upload and copy operations. */
int vf3_audio_channel_check_c(vf3_matrix_state *s,const vf3_ram_map *ram)
{
    RUNTIME_STEP(0x040154); R(15)-=32;
    RUNTIME_STEP(0x040156); vf3_matrix_write(ram,R(15)+28,R(4),4);
    RUNTIME_STEP(0x040158); vf3_matrix_write(ram,R(15)+24,R(5),4);
    RUNTIME_STEP(0x04015a); R(3)=R(5);
    RUNTIME_STEP(0x04015c); condition(s,(int32_t)R(3)>=0);
    RUNTIME_STEP(0x04015e);
    if ((int32_t)R(3)<0) {
        RUNTIME_STEP(0x040168); R(0)=0xffffffffu;
        goto done;
    }
    RUNTIME_STEP(0x040160); R(1)=8;
    RUNTIME_STEP(0x040162); R(2)=R(5);
    RUNTIME_STEP(0x040164); condition(s,(int32_t)R(2)>=(int32_t)R(1));
    RUNTIME_STEP(0x040166);
    if ((int32_t)R(2)>=8) {
        RUNTIME_STEP(0x040168); R(0)=0xffffffffu;
        goto done;
    }

    RUNTIME_STEP(0x040174); R(2)=vf3_matrix_read(ram,R(15)+28,4);
    RUNTIME_STEP(0x040176); vf3_matrix_write(ram,R(15)+4,R(2),4);
    RUNTIME_STEP(0x040178); R(3)=0x0c0cd554;
    RUNTIME_STEP(0x04017a); vf3_matrix_write(ram,R(15),R(3),4);
    RUNTIME_STEP(0x04017c); R(2)=0;
    RUNTIME_STEP(0x04017e); vf3_matrix_write(ram,R(15)+12,R(2),4);
    for (;;) {
        RUNTIME_STEP(0x040184); R(1)=vf3_matrix_read(ram,R(15)+4,4);
        RUNTIME_STEP(0x040186); R(1)+=1;
        RUNTIME_STEP(0x040188); vf3_matrix_write(ram,R(15)+4,R(1),4);
        RUNTIME_STEP(0x04018a); R(1)-=1;
        RUNTIME_STEP(0x04018c); R(3)=vf3_matrix_read(ram,R(1),1);
        RUNTIME_STEP(0x04018e); R(2)=vf3_matrix_read(ram,R(15),4);
        RUNTIME_STEP(0x040190); R(2)+=1;
        RUNTIME_STEP(0x040192); vf3_matrix_write(ram,R(15),R(2),4);
        RUNTIME_STEP(0x040194); R(2)-=1;
        RUNTIME_STEP(0x040196); R(1)=vf3_matrix_read(ram,R(2),1);
        RUNTIME_STEP(0x040198); condition(s,R(1)==R(3));
        RUNTIME_STEP(0x04019a);
        if (!(R(17)&1u)) {
            RUNTIME_STEP(0x04019c); R(0)=0xfffffffeu;
            goto done;
        }
        RUNTIME_STEP(0x0401a4); R(2)=vf3_matrix_read(ram,R(15)+12,4);
        RUNTIME_STEP(0x0401a6); R(2)+=1;
        RUNTIME_STEP(0x0401a8); vf3_matrix_write(ram,R(15)+12,R(2),4);
        RUNTIME_STEP(0x0401aa); R(3)=4;
        RUNTIME_STEP(0x0401ac); R(1)=vf3_matrix_read(ram,R(15)+12,4);
        RUNTIME_STEP(0x0401ae); condition(s,(int32_t)R(1)>=(int32_t)R(3));
        RUNTIME_STEP(0x0401b0);
        if ((int32_t)R(1)>=4) break;
    }

    RUNTIME_STEP(0x0401b2); R(0)=vf3_matrix_read(ram,R(15)+24,4);
    RUNTIME_STEP(0x0401b4); R(3)=R(0);
    RUNTIME_STEP(0x0401b6); R(0)<<=1;
    RUNTIME_STEP(0x0401b8); R(0)+=R(3);
    RUNTIME_STEP(0x0401ba); R(0)<<=2;
    RUNTIME_STEP(0x0401bc); R(0)=(uint32_t)(int32_t)(int8_t)R(0);
    RUNTIME_STEP(0x0401be); R(1)=0x0c19e310;
    RUNTIME_STEP(0x0401c0); R(0)=vf3_matrix_read(ram,R(1)+R(0),4);
    RUNTIME_STEP(0x0401c2); condition(s,R(0)==0xffffffffu);
    RUNTIME_STEP(0x0401c4);
    if (!(R(17)&1u)) {
        RUNTIME_STEP(0x0401c6); R(0)=0xfffffffdu;
        goto done;
    }

    RUNTIME_STEP(0x0401ce); R(2)=vf3_matrix_read(ram,R(15)+28,4);
    RUNTIME_STEP(0x0401d0); R(3)=vf3_matrix_read(ram,R(2)+8,4);
    RUNTIME_STEP(0x0401d2); vf3_matrix_write(ram,R(15)+16,R(3),4);
    RUNTIME_STEP(0x0401d4); R(3)=0xa0800088;
    RUNTIME_STEP(0x0401d6); R(1)=vf3_matrix_read(ram,R(3),4);
    RUNTIME_STEP(0x0401d8); vf3_matrix_write(ram,R(15)+20,R(1),4);
    RUNTIME_STEP(0x0401da); R(1)=vf3_matrix_read(ram,R(15)+16,4);
    RUNTIME_STEP(0x0401dc); R(2)=0x0c19e228;
    RUNTIME_STEP(0x0401de); R(0)=vf3_matrix_read(ram,R(2),4);
    RUNTIME_STEP(0x0401e0); R(0)+=R(1);
    RUNTIME_STEP(0x0401e2); R(2)=vf3_matrix_read(ram,R(15)+20,4);
    RUNTIME_STEP(0x0401e4); condition(s,(int32_t)R(0)>(int32_t)R(2));
    RUNTIME_STEP(0x0401e6);
    if ((int32_t)R(0)>(int32_t)R(2)) {
        RUNTIME_STEP(0x0401e8); R(0)=0xfffffffcu;
        goto done;
    }
    RUNTIME_STEP(0x0401f0); R(2)=0x0c19e230;
    RUNTIME_STEP(0x0401f2); R(3)=vf3_matrix_read(ram,R(2),4);
    RUNTIME_STEP(0x0401f4); condition(s,R(3)==0);
    RUNTIME_STEP(0x0401f6);
    if (!(R(17)&1u)) {
        RUNTIME_STEP(0x0401f8); R(0)=0xfffffffbu;
        goto done;
    }
    RUNTIME_STEP(0x040200); R(0)=0;
done:
    RUNTIME_STEP(0x040202); R(15)+=32;
    RUNTIME_STEP(0x040204); s->pc=R(16);
    return ram->oob==0;
}

/* Runtime-loaded upload submitter at 0x0c0400c0. The three arguments are a
 * sound-RAM source offset, a byte count, and the AICA DMA control word. The
 * firmware starts the DMA, then retries the retail queue command until the
 * producer accepts it or the captured 0x00400000-attempt limit expires. */
int vf3_audio_dma_submit_c(vf3_matrix_state *s,const vf3_ram_map *ram)
{
    const uint32_t alias=(R(16)&0xe0000000u)|0x0c000000u;
    RUNTIME_STEP(0x0400c0); R(15)-=4; vf3_matrix_write(ram,R(15),R(14),4);
    RUNTIME_STEP(0x0400c2); R(15)-=4; vf3_matrix_write(ram,R(15),R(16),4);
    RUNTIME_STEP(0x0400c4); R(15)-=12;
    RUNTIME_STEP(0x0400c6); vf3_matrix_write(ram,R(15)+8,R(4),4);
    RUNTIME_STEP(0x0400c8); vf3_matrix_write(ram,R(15)+4,R(5),4);
    RUNTIME_STEP(0x0400ca); vf3_matrix_write(ram,R(15),R(6),4);
    RUNTIME_STEP(0x0400cc); R(3)=0x5f800000;
    RUNTIME_STEP(0x0400ce); R(2)=vf3_matrix_read(ram,R(15)+8,4);
    RUNTIME_STEP(0x0400d0); R(2)+=R(3);
    RUNTIME_STEP(0x0400d2); R(1)=0xa0800090;
    RUNTIME_STEP(0x0400d4); vf3_matrix_write(ram,R(1),R(2),4);
    RUNTIME_STEP(0x0400d6); R(0)=vf3_matrix_read(ram,R(15)+4,4);
    RUNTIME_STEP(0x0400d8); R(3)+=R(0);
    RUNTIME_STEP(0x0400da); R(2)=0xa0800094;
    RUNTIME_STEP(0x0400dc); vf3_matrix_write(ram,R(2),R(3),4);
    RUNTIME_STEP(0x0400de); R(0)=vf3_matrix_read(ram,R(15),4);
    RUNTIME_STEP(0x0400e0); R(3)=0xa0800098;
    RUNTIME_STEP(0x0400e2); vf3_matrix_write(ram,R(3),R(0),4);
    RUNTIME_STEP(0x0400e4); R(14)=0;
    for (;;) {
        RUNTIME_STEP(0x0400ea); R(4)=0x002000a0;
        RUNTIME_STEP(0x0400ec); R(16)=alias+0x0400f0;
        if (!vf3_audio_queue_timed_at_c(s,ram,alias)) return 0;
        RUNTIME_STEP(0x0400ee);
        RUNTIME_STEP(0x0400f0); condition(s,R(0)==0);
        RUNTIME_STEP(0x0400f2);
        if (R(17)&1u) {
            RUNTIME_STEP(0x0400f4);
            RUNTIME_STEP(0x0400f6);
            RUNTIME_STEP(0x04010c); R(0)=0;
            break;
        }
        RUNTIME_STEP(0x0400f8); R(14)+=1;
        RUNTIME_STEP(0x0400fa); R(2)=0x00400000;
        RUNTIME_STEP(0x0400fc); condition(s,(int32_t)R(14)>=(int32_t)R(2));
        RUNTIME_STEP(0x0400fe);
        if (R(17)&1u) {
            RUNTIME_STEP(0x040100); R(0)=0x0000ff00;
            RUNTIME_STEP(0x040102); R(15)+=12;
            RUNTIME_STEP(0x040104); R(16)=vf3_matrix_read(ram,R(15),4); R(15)+=4;
            RUNTIME_STEP(0x040106); R(14)=vf3_matrix_read(ram,R(15),4); R(15)+=4;
            RUNTIME_STEP(0x040108); s->pc=R(16);
            return ram->oob==0;
        }
    }
    RUNTIME_STEP(0x04010e); R(15)+=12;
    RUNTIME_STEP(0x040110); R(16)=vf3_matrix_read(ram,R(15),4); R(15)+=4;
    RUNTIME_STEP(0x040112); R(14)=vf3_matrix_read(ram,R(15),4); R(15)+=4;
    RUNTIME_STEP(0x040114); s->pc=R(16);
    return ram->oob==0;
}

/* Runtime-loaded channel allocator at 0x0c040222. It accounts for the new
 * buffer, selects the preceding active channel's end (or the driver's base),
 * shifts later active channel offsets, programs the channel register, and
 * returns the allocated start while writing the final size through r7. */
int vf3_audio_channel_setup_c(vf3_matrix_state *s,const vf3_ram_map *ram)
{
    RUNTIME_STEP(0x040222); R(15)-=28;
    RUNTIME_STEP(0x040224); vf3_matrix_write(ram,R(15)+24,R(4),4);
    RUNTIME_STEP(0x040226); vf3_matrix_write(ram,R(15)+20,R(5),4);
    RUNTIME_STEP(0x040228); vf3_matrix_write(ram,R(15)+16,R(6),4);
    RUNTIME_STEP(0x04022a); vf3_matrix_write(ram,R(15)+12,R(7),4);
    RUNTIME_STEP(0x04022c); R(3)=0x0c19e228;
    RUNTIME_STEP(0x04022e); R(2)=vf3_matrix_read(ram,R(15)+16,4);
    RUNTIME_STEP(0x040230); R(1)=vf3_matrix_read(ram,R(3),4);
    RUNTIME_STEP(0x040232); R(1)+=R(2);
    RUNTIME_STEP(0x040234); vf3_matrix_write(ram,R(3),R(1),4);

    RUNTIME_STEP(0x040236); R(3)=vf3_matrix_read(ram,R(15)+24,4);
    RUNTIME_STEP(0x040238); R(0)=R(3);
    RUNTIME_STEP(0x04023a);
    RUNTIME_STEP(0x04023c); R(3)<<=1;
    RUNTIME_STEP(0x04023e); R(3)+=R(0);
    RUNTIME_STEP(0x040240); R(3)<<=2;
    RUNTIME_STEP(0x040242); R(3)=(uint32_t)(int32_t)(int8_t)R(3);
    RUNTIME_STEP(0x040244); R(2)=vf3_matrix_read(ram,R(15)+20,4);
    RUNTIME_STEP(0x040246); R(0)=0x0c19e310;
    RUNTIME_STEP(0x040248); vf3_matrix_write(ram,R(0)+R(3),R(2),4);
    RUNTIME_STEP(0x04024a); R(3)=vf3_matrix_read(ram,R(15)+24,4);
    RUNTIME_STEP(0x04024c); R(2)=R(3);
    RUNTIME_STEP(0x04024e); R(3)<<=1;
    RUNTIME_STEP(0x040250); R(3)+=R(2);
    RUNTIME_STEP(0x040252); R(3)<<=2;
    RUNTIME_STEP(0x040254); R(3)=(uint32_t)(int32_t)(int8_t)R(3);
    RUNTIME_STEP(0x040256); R(1)=vf3_matrix_read(ram,R(15)+16,4);
    RUNTIME_STEP(0x040258); R(0)=0x0c19e318;
    RUNTIME_STEP(0x04025a); vf3_matrix_write(ram,R(0)+R(3),R(1),4);
    RUNTIME_STEP(0x04025c); R(3)=vf3_matrix_read(ram,R(15)+24,4);
    RUNTIME_STEP(0x04025e); R(3)<<=2;
    RUNTIME_STEP(0x040260); R(2)=0xa0800060;
    RUNTIME_STEP(0x040262); R(3)+=R(2);
    RUNTIME_STEP(0x040264); R(1)=vf3_matrix_read(ram,R(15)+20,4);
    RUNTIME_STEP(0x040266); vf3_matrix_write(ram,R(3),R(1),4);
    RUNTIME_STEP(0x040268); R(3)=0;
    RUNTIME_STEP(0x04026a); vf3_matrix_write(ram,R(15)+8,R(3),4);
    RUNTIME_STEP(0x04026c); vf3_matrix_write(ram,R(15),R(3),4);
    RUNTIME_STEP(0x04026e); R(1)=vf3_matrix_read(ram,R(15)+24,4);
    RUNTIME_STEP(0x040270); R(1)-=1;
    RUNTIME_STEP(0x040272); vf3_matrix_write(ram,R(15)+4,R(1),4);
    RUNTIME_STEP(0x040274);
    RUNTIME_STEP(0x040276);

    for (;;) {
        RUNTIME_STEP(0x040288); R(0)=(uint32_t)(int32_t)(int8_t)vf3_matrix_read(ram,R(15)+4,1);
        RUNTIME_STEP(0x04028a); R(3)=R(0);
        RUNTIME_STEP(0x04028c); R(0)<<=1;
        RUNTIME_STEP(0x04028e); R(0)+=R(3);
        RUNTIME_STEP(0x040290); R(0)<<=2;
        RUNTIME_STEP(0x040292); R(0)=(uint32_t)(int32_t)(int8_t)R(0);
        RUNTIME_STEP(0x040294); R(1)=0x0c19e310;
        RUNTIME_STEP(0x040296); R(0)=vf3_matrix_read(ram,R(1)+R(0),4);
        RUNTIME_STEP(0x040298); condition(s,R(0)==0xffffffffu);
        RUNTIME_STEP(0x04029a);
        RUNTIME_STEP(0x04029c); R(2)=vf3_matrix_read(ram,R(15)+4,4);
        if (R(17)&1u) {
            RUNTIME_STEP(0x0402c6); R(1)=vf3_matrix_read(ram,R(15)+4,4);
            RUNTIME_STEP(0x0402c8); R(1)-=1;
            RUNTIME_STEP(0x0402ca); vf3_matrix_write(ram,R(15)+4,R(1),4);
            RUNTIME_STEP(0x0402cc); R(3)=vf3_matrix_read(ram,R(15)+4,4);
            RUNTIME_STEP(0x0402ce); condition(s,(int32_t)R(3)>=0);
            RUNTIME_STEP(0x0402d0);
            if (R(17)&1u) {
                RUNTIME_STEP(0x0402d2); R(1)=vf3_matrix_read(ram,R(15),4);
                continue;
            }
            break;
        }
        RUNTIME_STEP(0x04029e); R(3)=R(2);
        RUNTIME_STEP(0x0402a0); R(2)<<=1;
        RUNTIME_STEP(0x0402a2); R(2)+=R(3);
        RUNTIME_STEP(0x0402a4); R(2)<<=2;
        RUNTIME_STEP(0x0402a6); R(2)=(uint32_t)(int32_t)(int8_t)R(2);
        RUNTIME_STEP(0x0402a8); R(0)=vf3_matrix_read(ram,R(15)+4,4);
        RUNTIME_STEP(0x0402aa); R(3)=R(0);
        RUNTIME_STEP(0x0402ac); R(0)<<=1;
        RUNTIME_STEP(0x0402ae); R(0)+=R(3);
        RUNTIME_STEP(0x0402b0); R(0)<<=2;
        RUNTIME_STEP(0x0402b2); R(0)=(uint32_t)(int32_t)(int8_t)R(0);
        RUNTIME_STEP(0x0402b4); R(3)=R(1);
        RUNTIME_STEP(0x0402b6); R(0)+=R(3);
        RUNTIME_STEP(0x0402b8); R(3)=vf3_matrix_read(ram,R(0)+8,4);
        RUNTIME_STEP(0x0402ba); R(0)=0x0c19e314;
        RUNTIME_STEP(0x0402bc); R(2)=vf3_matrix_read(ram,R(0)+R(2),4);
        RUNTIME_STEP(0x0402be); R(2)+=R(3);
        RUNTIME_STEP(0x0402c0); vf3_matrix_write(ram,R(15),R(2),4);
        RUNTIME_STEP(0x0402c2);
        RUNTIME_STEP(0x0402c4);
        break;
    }

    RUNTIME_STEP(0x0402d2); R(1)=vf3_matrix_read(ram,R(15),4);
    RUNTIME_STEP(0x0402d4); condition(s,R(1)==0);
    RUNTIME_STEP(0x0402d6);
    RUNTIME_STEP(0x0402d8); R(1)=0x0c19e21c;
    if (R(17)&1u) {
        RUNTIME_STEP(0x0402da); R(2)=vf3_matrix_read(ram,R(1),4);
        RUNTIME_STEP(0x0402dc); vf3_matrix_write(ram,R(15),R(2),4);
    }
    RUNTIME_STEP(0x0402de); R(3)=vf3_matrix_read(ram,R(15)+24,4);
    RUNTIME_STEP(0x0402e0); R(2)=R(3);
    RUNTIME_STEP(0x0402e2); R(3)<<=1;
    RUNTIME_STEP(0x0402e4); R(3)+=R(2);
    RUNTIME_STEP(0x0402e6); R(3)<<=2;
    RUNTIME_STEP(0x0402e8); R(3)=(uint32_t)(int32_t)(int8_t)R(3);
    RUNTIME_STEP(0x0402ea); R(1)=vf3_matrix_read(ram,R(15),4);
    RUNTIME_STEP(0x0402ec); R(0)=0x0c19e314;
    RUNTIME_STEP(0x0402ee); vf3_matrix_write(ram,R(0)+R(3),R(1),4);
    RUNTIME_STEP(0x0402f0); R(3)=vf3_matrix_read(ram,R(15)+24,4);
    RUNTIME_STEP(0x0402f2); R(3)+=1;
    RUNTIME_STEP(0x0402f4); vf3_matrix_write(ram,R(15)+4,R(3),4);
    RUNTIME_STEP(0x0402f6);
    RUNTIME_STEP(0x0402f8);

    for (;;) {
        RUNTIME_STEP(0x04034e); R(3)=8;
        RUNTIME_STEP(0x040350); R(1)=vf3_matrix_read(ram,R(15)+4,4);
        RUNTIME_STEP(0x040352); condition(s,(int32_t)R(1)>=(int32_t)R(3));
        RUNTIME_STEP(0x040354);
        RUNTIME_STEP(0x040356); R(3)=vf3_matrix_read(ram,R(15)+12,4);
        if (R(17)&1u) break;
        RUNTIME_STEP(0x040308); R(0)=(uint32_t)(int32_t)(int8_t)vf3_matrix_read(ram,R(15)+4,1);
        RUNTIME_STEP(0x04030a); R(3)=R(0);
        RUNTIME_STEP(0x04030c); R(0)<<=1;
        RUNTIME_STEP(0x04030e); R(0)+=R(3);
        RUNTIME_STEP(0x040310); R(0)<<=2;
        RUNTIME_STEP(0x040312); R(0)=(uint32_t)(int32_t)(int8_t)R(0);
        RUNTIME_STEP(0x040314); R(1)=0x0c19e310;
        RUNTIME_STEP(0x040316); R(0)=vf3_matrix_read(ram,R(1)+R(0),4);
        RUNTIME_STEP(0x040318); condition(s,R(0)==0xffffffffu);
        RUNTIME_STEP(0x04031a);
        RUNTIME_STEP(0x04031c); R(2)=vf3_matrix_read(ram,R(15)+4,4);
        if (!(R(17)&1u)) {
            RUNTIME_STEP(0x04031e); R(3)=R(2);
            RUNTIME_STEP(0x040320); R(2)<<=1;
            RUNTIME_STEP(0x040322); R(2)+=R(3);
            RUNTIME_STEP(0x040324); R(2)<<=2;
            RUNTIME_STEP(0x040326); R(2)=(uint32_t)(int32_t)(int8_t)R(2);
            RUNTIME_STEP(0x040328); R(0)=0x0c19e318;
            RUNTIME_STEP(0x04032a); R(3)=vf3_matrix_read(ram,R(0)+R(2),4);
            RUNTIME_STEP(0x04032c); R(0)=vf3_matrix_read(ram,R(15)+8,4);
            RUNTIME_STEP(0x04032e); R(0)+=R(3);
            RUNTIME_STEP(0x040330); vf3_matrix_write(ram,R(15)+8,R(0),4);
            RUNTIME_STEP(0x040332); R(2)=vf3_matrix_read(ram,R(15)+4,4);
            RUNTIME_STEP(0x040334); R(3)=R(2);
            RUNTIME_STEP(0x040336); R(2)<<=1;
            RUNTIME_STEP(0x040338); R(2)+=R(3);
            RUNTIME_STEP(0x04033a); R(2)<<=2;
            RUNTIME_STEP(0x04033c); R(2)=(uint32_t)(int32_t)(int8_t)R(2);
            RUNTIME_STEP(0x04033e); R(0)=0x0c19e314;
            RUNTIME_STEP(0x040340); R(3)=vf3_matrix_read(ram,R(15)+16,4);
            RUNTIME_STEP(0x040342); R(1)=vf3_matrix_read(ram,R(0)+R(2),4);
            RUNTIME_STEP(0x040344); R(1)+=R(3);
            RUNTIME_STEP(0x040346); vf3_matrix_write(ram,R(0)+R(2),R(1),4);
        }
        RUNTIME_STEP(0x040348); R(2)=vf3_matrix_read(ram,R(15)+4,4);
        RUNTIME_STEP(0x04034a); R(2)+=1;
        RUNTIME_STEP(0x04034c); vf3_matrix_write(ram,R(15)+4,R(2),4);
    }

    RUNTIME_STEP(0x040358); R(2)=vf3_matrix_read(ram,R(15)+8,4);
    RUNTIME_STEP(0x04035a); vf3_matrix_write(ram,R(3),R(2),4);
    RUNTIME_STEP(0x04035c); R(0)=vf3_matrix_read(ram,R(15),4);
    RUNTIME_STEP(0x04035e); R(15)+=28;
    RUNTIME_STEP(0x040360); s->pc=R(16);
    return ram->oob==0;
}

/* Runtime-loaded transfer wrapper at 0x0c0406b2. It validates the request,
 * allocates a channel buffer, posts the ARM7 command, waits for DMA status,
 * optionally transfers the buffer, copies the source words, and releases the
 * AICA transfer flag. */
int vf3_audio_transfer_c(vf3_matrix_state *s,const vf3_ram_map *ram)
{
    const uint32_t alias=(R(16)&0xe0000000u)|0x0c000000u;
    RUNTIME_STEP(0x0406b2); R(15)-=4; vf3_matrix_write(ram,R(15),R(14),4);
    RUNTIME_STEP(0x0406b4); R(15)-=4; vf3_matrix_write(ram,R(15),R(13),4);
    RUNTIME_STEP(0x0406b6); R(15)-=4; vf3_matrix_write(ram,R(15),R(12),4);
    RUNTIME_STEP(0x0406b8); R(15)-=4; vf3_matrix_write(ram,R(15),R(16),4);
    RUNTIME_STEP(0x0406ba); R(15)-=28;
    RUNTIME_STEP(0x0406bc); vf3_matrix_write(ram,R(15)+24,R(4),4);
    RUNTIME_STEP(0x0406be); vf3_matrix_write(ram,R(15)+20,R(5),4);
    RUNTIME_STEP(0x0406c0); R(5)=vf3_matrix_read(ram,R(15)+20,4);
    RUNTIME_STEP(0x0406c2); R(4)=vf3_matrix_read(ram,R(15)+24,4);
    RUNTIME_STEP(0x0406c4); R(16)=alias+0x0406c8;
    if (!vf3_audio_channel_check_c(s,ram)) return 0;
    RUNTIME_STEP(0x0406c6);
    RUNTIME_STEP(0x0406c8); vf3_matrix_write(ram,R(15)+4,R(0),4);
    RUNTIME_STEP(0x0406ca); condition(s,R(0)==0);
    RUNTIME_STEP(0x0406cc);
    if (!(R(17)&1u)) {
        RUNTIME_STEP(0x0406ce);
        goto cleanup;
    }

    RUNTIME_STEP(0x0406d2); R(2)=vf3_matrix_read(ram,R(15)+24,4);
    RUNTIME_STEP(0x0406d4); R(3)=vf3_matrix_read(ram,R(2)+8,4);
    RUNTIME_STEP(0x0406d6); vf3_matrix_write(ram,R(15)+12,R(3),4);
    RUNTIME_STEP(0x0406d8); R(1)=vf3_matrix_read(ram,R(2)+4,4);
    RUNTIME_STEP(0x0406da); vf3_matrix_write(ram,R(15)+8,R(1),4);
    RUNTIME_STEP(0x0406dc); R(7)=R(15);
    RUNTIME_STEP(0x0406de); R(6)=vf3_matrix_read(ram,R(15)+12,4);
    RUNTIME_STEP(0x0406e0); R(5)=vf3_matrix_read(ram,R(15)+8,4);
    RUNTIME_STEP(0x0406e2); R(4)=vf3_matrix_read(ram,R(15)+20,4);
    RUNTIME_STEP(0x0406e4); R(16)=alias+0x0406e8;
    if (!vf3_audio_channel_setup_c(s,ram)) return 0;
    RUNTIME_STEP(0x0406e6);
    RUNTIME_STEP(0x0406e8); vf3_matrix_write(ram,R(15)+16,R(0),4);
    RUNTIME_STEP(0x0406ea); R(14)=0;
    RUNTIME_STEP(0x0406ec);
    RUNTIME_STEP(0x0406ee);
    for (;;) {
        RUNTIME_STEP(0x0406f0); R(4)=0x18a0;
        RUNTIME_STEP(0x0406f2); R(16)=alias+0x0406f6;
        if (!vf3_audio_queue_timed_at_c(s,ram,alias)) return 0;
        RUNTIME_STEP(0x0406f4);
        RUNTIME_STEP(0x0406f6); condition(s,R(0)==0);
        RUNTIME_STEP(0x0406f8);
        if (R(17)&1u) {
            RUNTIME_STEP(0x0406fa);
            RUNTIME_STEP(0x0406fc);
            break;
        }
        RUNTIME_STEP(0x0406fe); R(14)+=1;
        RUNTIME_STEP(0x040700); R(3)=0x00400000;
        RUNTIME_STEP(0x040702); condition(s,(int32_t)R(14)>=(int32_t)R(3));
        RUNTIME_STEP(0x040704);
        if (R(17)&1u) {
            RUNTIME_STEP(0x040706); R(0)=0x0000ff00;
            RUNTIME_STEP(0x040708);
            RUNTIME_STEP(0x04070a);
            goto cleanup;
        }
    }

    RUNTIME_STEP(0x040714); R(14)=0;
    RUNTIME_STEP(0x040716);
    RUNTIME_STEP(0x040718);
    for (;;) {
        RUNTIME_STEP(0x04071a); R(3)=0xa08000b4;
        RUNTIME_STEP(0x04071c); R(2)=vf3_matrix_read(ram,R(3),4);
        RUNTIME_STEP(0x04071e); condition(s,R(2)==0);
        RUNTIME_STEP(0x040720);
        if (!(R(17)&1u)) {
            RUNTIME_STEP(0x040722);
            RUNTIME_STEP(0x040724);
            break;
        }
        RUNTIME_STEP(0x040726); R(14)+=1;
        RUNTIME_STEP(0x040728); R(3)=0x00400000;
        RUNTIME_STEP(0x04072a); condition(s,(int32_t)R(14)>=(int32_t)R(3));
        RUNTIME_STEP(0x04072c);
        if (!(R(17)&1u)) continue;
        RUNTIME_STEP(0x04072e); R(0)=0x0000ff00;
        RUNTIME_STEP(0x040730);
        RUNTIME_STEP(0x040732);
        goto cleanup;
    }

    RUNTIME_STEP(0x040734); R(3)=vf3_matrix_read(ram,R(15),4);
    RUNTIME_STEP(0x040736); condition(s,R(3)==0);
    RUNTIME_STEP(0x040738);
    if (!(R(17)&1u)) {
        RUNTIME_STEP(0x04073a); R(6)=vf3_matrix_read(ram,R(15),4);
        RUNTIME_STEP(0x04073c); R(3)=vf3_matrix_read(ram,R(15)+12,4);
        RUNTIME_STEP(0x04073e); R(5)=vf3_matrix_read(ram,R(15)+16,4);
        RUNTIME_STEP(0x040740); R(5)+=R(3);
        RUNTIME_STEP(0x040742); R(4)=vf3_matrix_read(ram,R(15)+16,4);
        RUNTIME_STEP(0x040744); R(16)=alias+0x040748;
        if (!vf3_audio_dma_submit_c(s,ram)) return 0;
        RUNTIME_STEP(0x040746);
        RUNTIME_STEP(0x040748); vf3_matrix_write(ram,R(15)+4,R(0),4);
        RUNTIME_STEP(0x04074a); condition(s,R(0)==0);
        RUNTIME_STEP(0x04074c);
        if (!(R(17)&1u)) {
            RUNTIME_STEP(0x04074e);
            RUNTIME_STEP(0x040750);
            goto cleanup;
        }
        RUNTIME_STEP(0x040752);
        RUNTIME_STEP(0x040754);
        for (;;) {
            RUNTIME_STEP(0x040756); R(16)=alias+0x04075a;
            if (!vf3_audio_dma_busy_c(s,ram)) return 0;
            RUNTIME_STEP(0x040758);
            RUNTIME_STEP(0x04075a); condition(s,R(0)==0);
            RUNTIME_STEP(0x04075c);
            if (R(17)&1u) break;
        }
    }

    RUNTIME_STEP(0x04075e); R(13)=vf3_matrix_read(ram,R(15)+24,4);
    RUNTIME_STEP(0x040760); R(12)=vf3_matrix_read(ram,R(15)+16,4);
    RUNTIME_STEP(0x040762); R(14)=0;
    RUNTIME_STEP(0x040764);
    RUNTIME_STEP(0x040766);
    for (;;) {
        RUNTIME_STEP(0x040768); R(2)=R(12);
        RUNTIME_STEP(0x04076a); R(12)+=4;
        RUNTIME_STEP(0x04076c); R(3)=vf3_matrix_read(ram,R(13),4); R(13)+=4;
        RUNTIME_STEP(0x04076e); vf3_matrix_write(ram,R(2),R(3),4);
        RUNTIME_STEP(0x040770); R(14)+=1;
        RUNTIME_STEP(0x040772); R(2)=vf3_matrix_read(ram,R(15)+12,4);
        RUNTIME_STEP(0x040774); R(2)>>=2;
        RUNTIME_STEP(0x040776); condition(s,R(14)>=R(2));
        RUNTIME_STEP(0x040778);
        if (R(17)&1u) break;
    }

    RUNTIME_STEP(0x04077a); R(2)=1;
    RUNTIME_STEP(0x04077c); R(3)=0xa08000b0;
    RUNTIME_STEP(0x04077e); vf3_matrix_write(ram,R(3),R(2),4);
    RUNTIME_STEP(0x040780); R(14)=0;
    RUNTIME_STEP(0x040782);
    RUNTIME_STEP(0x040784);
    for (;;) {
        RUNTIME_STEP(0x040786); R(2)=0xa08000b4;
        RUNTIME_STEP(0x040788); R(3)=vf3_matrix_read(ram,R(2),4);
        RUNTIME_STEP(0x04078a); condition(s,R(3)==0);
        RUNTIME_STEP(0x04078c);
        if (R(17)&1u) {
            RUNTIME_STEP(0x04078e);
            RUNTIME_STEP(0x040790);
            break;
        }
        RUNTIME_STEP(0x040792); R(14)+=1;
        RUNTIME_STEP(0x040794); R(2)=0x00400000;
        RUNTIME_STEP(0x040796); condition(s,(int32_t)R(14)>=(int32_t)R(2));
        RUNTIME_STEP(0x040798);
        if (!(R(17)&1u)) continue;
        RUNTIME_STEP(0x04079a); R(0)=0x0000ff00;
        RUNTIME_STEP(0x04079c);
        RUNTIME_STEP(0x04079e);
        goto cleanup;
    }
    RUNTIME_STEP(0x0407b0); R(2)=0;
    RUNTIME_STEP(0x0407b2); R(3)=0xa08000b0;
    RUNTIME_STEP(0x0407b4); vf3_matrix_write(ram,R(3),R(2),4);
    RUNTIME_STEP(0x0407b6); R(0)=0;
    RUNTIME_STEP(0x0407b8);
    RUNTIME_STEP(0x0407ba);

cleanup:
    RUNTIME_STEP(0x0407bc); R(15)+=28;
    RUNTIME_STEP(0x0407be); R(16)=vf3_matrix_read(ram,R(15),4); R(15)+=4;
    RUNTIME_STEP(0x0407c0); R(12)=vf3_matrix_read(ram,R(15),4); R(15)+=4;
    RUNTIME_STEP(0x0407c2); R(13)=vf3_matrix_read(ram,R(15),4); R(15)+=4;
    RUNTIME_STEP(0x0407c4); R(14)=vf3_matrix_read(ram,R(15),4); R(15)+=4;
    RUNTIME_STEP(0x0407c6); s->pc=R(16);
    return ram->oob==0;
}
