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
extern int vf3_audio_queue_at_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
static void condition(vf3_matrix_state *s,int value)
{ R(17)=(R(17)&~1u)|(value!=0); }
static void push(vf3_matrix_state *s,const vf3_ram_map *ram,uint32_t value)
{ R(15)-=4; vf3_matrix_write(ram,R(15),value,4); }
static uint32_t pop(vf3_matrix_state *s,const vf3_ram_map *ram)
{ uint32_t value=vf3_matrix_read(ram,R(15),4); R(15)+=4; return value; }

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
    PHYS_STEP(0x04013c);
    R(2)=0xa0800098;
    PHYS_STEP(0x04013e);
    R(3)=vf3_matrix_read(ram,R(2),4);
    PHYS_STEP(0x040140);
    condition(s,R(3)!=0);
    PHYS_STEP(0x040142);
    if (R(17)&1u) {
        PHYS_STEP(0x040144); R(0)=1;
        PHYS_STEP(0x040146);
    } else {
        PHYS_STEP(0x04014a); R(0)=0;
        PHYS_STEP(0x04014c);
    }
    s->pc=R(16);
    return ram->oob==0;
}

/* Runtime-loaded channel eligibility check at 0x0c040154. Preserve its
 * 32-byte guest frame because the caller reuses this stack area for the
 * following upload and copy operations. */
int vf3_audio_channel_check_c(vf3_matrix_state *s,const vf3_ram_map *ram)
{
    PHYS_STEP(0x040154); R(15)-=32;
    PHYS_STEP(0x040156); vf3_matrix_write(ram,R(15)+28,R(4),4);
    PHYS_STEP(0x040158); vf3_matrix_write(ram,R(15)+24,R(5),4);
    PHYS_STEP(0x04015a); R(3)=R(5);
    PHYS_STEP(0x04015c); condition(s,(int32_t)R(3)>=0);
    PHYS_STEP(0x04015e);
    if ((int32_t)R(3)<0) {
        PHYS_STEP(0x040168); R(0)=0xffffffffu;
        goto done;
    }
    PHYS_STEP(0x040160); R(1)=8;
    PHYS_STEP(0x040162); R(2)=R(5);
    PHYS_STEP(0x040164); condition(s,(int32_t)R(2)>=(int32_t)R(1));
    PHYS_STEP(0x040166);
    if ((int32_t)R(2)>=8) {
        PHYS_STEP(0x040168); R(0)=0xffffffffu;
        goto done;
    }

    PHYS_STEP(0x040174); R(2)=vf3_matrix_read(ram,R(15)+28,4);
    PHYS_STEP(0x040176); vf3_matrix_write(ram,R(15)+4,R(2),4);
    PHYS_STEP(0x040178); R(3)=0x0c0cd554;
    PHYS_STEP(0x04017a); vf3_matrix_write(ram,R(15),R(3),4);
    PHYS_STEP(0x04017c); R(2)=0;
    PHYS_STEP(0x04017e); vf3_matrix_write(ram,R(15)+12,R(2),4);
    for (;;) {
        PHYS_STEP(0x040184); R(1)=vf3_matrix_read(ram,R(15)+4,4);
        PHYS_STEP(0x040186); R(1)+=1;
        PHYS_STEP(0x040188); vf3_matrix_write(ram,R(15)+4,R(1),4);
        PHYS_STEP(0x04018a); R(1)-=1;
        PHYS_STEP(0x04018c); R(3)=vf3_matrix_read(ram,R(1),1);
        PHYS_STEP(0x04018e); R(2)=vf3_matrix_read(ram,R(15),4);
        PHYS_STEP(0x040190); R(2)+=1;
        PHYS_STEP(0x040192); vf3_matrix_write(ram,R(15),R(2),4);
        PHYS_STEP(0x040194); R(2)-=1;
        PHYS_STEP(0x040196); R(1)=vf3_matrix_read(ram,R(2),1);
        PHYS_STEP(0x040198); condition(s,R(1)==R(3));
        PHYS_STEP(0x04019a);
        if (!(R(17)&1u)) {
            PHYS_STEP(0x04019c); R(0)=0xfffffffeu;
            goto done;
        }
        PHYS_STEP(0x0401a4); R(2)=vf3_matrix_read(ram,R(15)+12,4);
        PHYS_STEP(0x0401a6); R(2)+=1;
        PHYS_STEP(0x0401a8); vf3_matrix_write(ram,R(15)+12,R(2),4);
        PHYS_STEP(0x0401aa); R(3)=4;
        PHYS_STEP(0x0401ac); R(1)=vf3_matrix_read(ram,R(15)+12,4);
        PHYS_STEP(0x0401ae); condition(s,(int32_t)R(1)>=(int32_t)R(3));
        PHYS_STEP(0x0401b0);
        if ((int32_t)R(1)>=4) break;
    }

    PHYS_STEP(0x0401b2); R(0)=vf3_matrix_read(ram,R(15)+24,4);
    PHYS_STEP(0x0401b4); R(3)=R(0);
    PHYS_STEP(0x0401b6); R(0)<<=1;
    PHYS_STEP(0x0401b8); R(0)+=R(3);
    PHYS_STEP(0x0401ba); R(0)<<=2;
    PHYS_STEP(0x0401bc); R(0)=(uint32_t)(int32_t)(int8_t)R(0);
    PHYS_STEP(0x0401be); R(1)=0x0c19e310;
    PHYS_STEP(0x0401c0); R(0)=vf3_matrix_read(ram,R(1)+R(0),4);
    PHYS_STEP(0x0401c2); condition(s,R(0)==0xffffffffu);
    PHYS_STEP(0x0401c4);
    if (!(R(17)&1u)) {
        PHYS_STEP(0x0401c6); R(0)=0xfffffffdu;
        goto done;
    }

    PHYS_STEP(0x0401ce); R(2)=vf3_matrix_read(ram,R(15)+28,4);
    PHYS_STEP(0x0401d0); R(3)=vf3_matrix_read(ram,R(2)+8,4);
    PHYS_STEP(0x0401d2); vf3_matrix_write(ram,R(15)+16,R(3),4);
    PHYS_STEP(0x0401d4); R(3)=0xa0800088;
    PHYS_STEP(0x0401d6); R(1)=vf3_matrix_read(ram,R(3),4);
    PHYS_STEP(0x0401d8); vf3_matrix_write(ram,R(15)+20,R(1),4);
    PHYS_STEP(0x0401da); R(1)=vf3_matrix_read(ram,R(15)+16,4);
    PHYS_STEP(0x0401dc); R(2)=0x0c19e228;
    PHYS_STEP(0x0401de); R(0)=vf3_matrix_read(ram,R(2),4);
    PHYS_STEP(0x0401e0); R(0)+=R(1);
    PHYS_STEP(0x0401e2); R(2)=vf3_matrix_read(ram,R(15)+20,4);
    PHYS_STEP(0x0401e4); condition(s,(int32_t)R(0)>(int32_t)R(2));
    PHYS_STEP(0x0401e6);
    if ((int32_t)R(0)>(int32_t)R(2)) {
        PHYS_STEP(0x0401e8); R(0)=0xfffffffcu;
        goto done;
    }
    PHYS_STEP(0x0401f0); R(2)=0x0c19e230;
    PHYS_STEP(0x0401f2); R(3)=vf3_matrix_read(ram,R(2),4);
    PHYS_STEP(0x0401f4); condition(s,R(3)==0);
    PHYS_STEP(0x0401f6);
    if (!(R(17)&1u)) {
        PHYS_STEP(0x0401f8); R(0)=0xfffffffbu;
        goto done;
    }
    PHYS_STEP(0x040200); R(0)=0;
done:
    PHYS_STEP(0x040202); R(15)+=32;
    PHYS_STEP(0x040204); s->pc=R(16);
    return ram->oob==0;
}
