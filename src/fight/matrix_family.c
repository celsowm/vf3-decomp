/* Matrix stack, affine transforms and register-bank adapters. This source
 * uses matrix/vector loops; it neither decodes opcodes nor executes the ROM. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
int vf3_clip_strip_c(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_clip_strip_writers_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_clip_strip_writers_adapter_contains(uint32_t);
int vf3_selection_unlock_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_scene_input_transition_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_scene_replay_transition_c(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_replay_pair_reset_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_replay_action_reset_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_replay_orientation_reset_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_scene_round_decision_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
int vf3_result_statistics_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_result_record_entry_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_survey_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_survey_adapter_contains(uint32_t);
int vf3_tenpp_leaf_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_leaf_adapter_contains(uint32_t);
int vf3_tenpp_complex_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_complex_adapter_contains(uint32_t);
int vf3_tenpp_acceptance_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_acceptance_adapter_contains(uint32_t);
int vf3_tenpp_planned_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_planned_adapter_contains(uint32_t);
int vf3_tenpp_large_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_large_adapter_contains(uint32_t);
int vf3_tenpp_recovery_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_recovery_adapter_contains(uint32_t);
int vf3_tenpp_expanded_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_expanded_adapter_contains(uint32_t);
int vf3_sweep_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_sweep_adapter_contains(uint32_t);
int vf3_advance_closure_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_closure_adapter_contains(uint32_t);
int vf3_advance_worker_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_worker_adapter_contains(uint32_t);
int vf3_advance_leaf_ranked_more_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_leaf_ranked_more_adapter_contains(uint32_t);
int vf3_advance_leaf_ranked_remainder_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_leaf_ranked_remainder_adapter_contains(uint32_t);
int vf3_advance_05b20e_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_05b20e_adapter_contains(uint32_t);
int vf3_advance_dynamic_06129c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_resource_descriptor(vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_descriptor_flags(vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_scene_entry_reset(vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_scene_commands(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_scene_selector(vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_static_helpers(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_controller_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_controller_adapter_contains(uint32_t);
int vf3_advance_render_helpers(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_vector_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_vector_adapter_contains(uint32_t);
int vf3_advance_record_render(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_config_editors(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_config_editors_contains(uint32_t);
int vf3_advance_client_wrappers(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_state_helpers(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_continuation_input_controls(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_command_encoders(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_channels_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_submission_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_style_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_dma_busy_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_channel_check_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_dma_submit_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_channel_setup_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_transfer_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_actor_clear_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_audio_encoder_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t,int);
int vf3_audio_request_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t,int);
int vf3_audio_input_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
int vf3_audio_fight_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
int vf3_motion_frame_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
int vf3_task_driver_c(vf3_matrix_state*,const vf3_ram_map*,uint32_t);
int vf3_task_driver_poll_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_task_driver_yield_c(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_task_driver_restore_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_task_driver_retire_c(vf3_matrix_state*,const vf3_ram_map*);
int vf3_task_callback_select(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_resource_ranges(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_flag_command(vf3_matrix_state*,const vf3_ram_map*);
int vf3_percentage_aux_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_group_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_group_adapter_contains(uint32_t);
int vf3_motion_initialize_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_initialize_adapter_contains(uint32_t);
int vf3_motion_style_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_style_adapter_contains(uint32_t);
int vf3_percentage_aux_adapter_contains(uint32_t);
int vf3_percentage_family_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_percentage_family_adapter_contains(uint32_t);
int vf3_scene_indicator(vf3_matrix_state*,const vf3_ram_map*);
int vf3_random_fraction(vf3_matrix_state*,const vf3_ram_map*);
int vf3_resource_index_reset(vf3_matrix_state*,const vf3_ram_map*);
int vf3_texture_storage(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_texture_size_class(vf3_matrix_state*,const vf3_ram_map*);
int vf3_model_render_fields(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_vertex_weight_curve(vf3_matrix_state*,const vf3_ram_map*);
int vf3_weighted_vertex(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_record_pool_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_record_pool_adapter_contains(uint32_t);
int vf3_indexed_vertex_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_indexed_vertex_adapter_contains(uint32_t);
int vf3_object_pool_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_object_pool_adapter_contains(uint32_t);
int vf3_motion_model_selection(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_script_scale_command(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_script_position_command(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_descriptor_command(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_task_text_command(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_family_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_family_adapter_contains(uint32_t);
int vf3_target_extra_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_extra_adapter_contains(uint32_t);
int vf3_target_broad_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_broad_adapter_contains(uint32_t);
int vf3_target_extended_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_extended_adapter_contains(uint32_t);
int vf3_target_closure_step(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_closure_step_contains(uint32_t);
int vf3_target_scene_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_scene_adapter_contains(uint32_t);
int vf3_target_remaining_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_remaining_adapter_contains(uint32_t);
int vf3_target_retained_scene_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_retained_scene_adapter_contains(uint32_t);
int vf3_target_dependency_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_dependency_adapter_contains(uint32_t);
int vf3_target_record_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_record_adapter_contains(uint32_t);
int vf3_target_configuration_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_configuration_adapter_contains(uint32_t);
int vf3_target_action_selector_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_target_action_selector_adapter_contains(uint32_t);
int vf3_continuation_allocator_helpers(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_continuation_matrix_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_continuation_matrix_adapter_contains(uint32_t);
int vf3_advance_small_tail_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_small_tail_adapter_contains(uint32_t);
int vf3_advance_medium_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_medium_adapter_contains(uint32_t);
int vf3_advance_client_helper_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_client_helper_adapter_contains(uint32_t);
int vf3_advance_branch_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_advance_branch_adapter_contains(uint32_t);
#include "fight/sh4_matrix.h"
#include "fight/sh4_fpu.h"
#include "fight/fpu_tz.h"
#include "render/ta_stream.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define rd vf3_matrix_read
#define wr vf3_matrix_write
#define load vf3_matrix_load
#define store vf3_matrix_store
#define mov vf3_matrix_move
#define swap_banks vf3_matrix_swap
#define R(n) s->v[n]
#define FR(n) s->v[21+(n)]
#define XF(n) s->v[37+(n)]
#define FPSCR s->v[18]
#define FPUL s->v[53]
static void t(vf3_matrix_state*s,int v) { R(17)=(R(17)&~1u)|(v!=0); }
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
static unsigned width(vf3_matrix_state*s) { return (FPSCR&0x100000u)?8:4; }
static uint32_t *bank(vf3_matrix_state*s,unsigned n) {
    if(width(s)==4) return &FR(n);
    return (n&1)?&XF(n&~1u):&FR(n&~1u);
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
static int transform(vf3_matrix_state*s,unsigned base) {
    return vf3_fpu_ftrv(&XF(0),&FR(base),FPSCR,&FR(base));
}
static void push(vf3_matrix_state*s,const vf3_ram_map*ram,uint32_t value) { R(15)-=4; wr(ram,R(15),value,4); }
static uint32_t pop(vf3_matrix_state*s,const vf3_ram_map*ram) { uint32_t a=rd(ram,R(15),4); R(15)+=4; return a; }
int vf3_controller_merge_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_controller_port_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_controller_secondary_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_geometry_angles_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_angle_wrap_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_packed_direction_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_clipped_vertices_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_project_point_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_polygon_hit_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_scene_insert_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_contact_frame_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_contact_init_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_contact_history_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_round_score_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_round_transition_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_settings_menu_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_render_lanes_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_history_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_history_scan_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_callback_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_initializer_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_interpolate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_round_clear_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_clip_triangle_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_plain_weight_vertex_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_clip_attributes_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_round_clock_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_replay_flow_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_actor_history_run_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_end_predicate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_secondary_dispatch_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_primary_dispatch_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_intro_logo_wait_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_intro_demo_start_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_intro_actor_activate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_intro_demo_loop_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_event_dispatch_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_dispatch_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_current_set_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_method_enumerate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_flag_value_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_transfer_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_priv_tail_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_object_vtbl_dispatch_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_clear_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_matrix_op_jump_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_validate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_box_grow_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_buffer_prepare_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_cache_line_invalidate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_cache_frame_epilogue_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_cache_range_maintenance_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_cache_range_writeback_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_dispatch_vector_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_event_object_callback_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_method_dispatch_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_scene_object_enumerate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_string_match_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_scene_object_string_hash_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_object_initialize_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_round_retire_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_scene_activate_predicate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_ready_marker_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_completion_status_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_wait_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_timed_boundary_effect_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_list_interpolate_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_list_move_head_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_cubic_channel_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_geometry_callback_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_replay_record_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_history_record_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_contact_history_helpers_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_aggregate_frame_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_radial_wrapper_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_ring_bound_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_radial_bound_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_vector_sum_c(vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_geometry_intersections_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *,uint32_t);
int vf3_actor_table_apply_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_actor_table_family_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_actor_table_literal_c(uint32_t,vf3_matrix_state *,const vf3_ram_map *);
int vf3_motion_settle_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_command_retire_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_event_admission_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_size_profile_init_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_profile_clear_c(vf3_matrix_state *,const vf3_ram_map *);
int vf3_actor_profile_pair_c(vf3_matrix_state *,const vf3_ram_map *);
/* The seventh gap module (the bodies the fight scene runs and no earlier
 * module owns).  Declared here instead of in matrix_family.h: that header is
 * included by every generated adapter, and touching it rebuilds them all. */
int vf3_gap_b07_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_gap_b07_adapter_contains(uint32_t);

/* First batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch1_adapter_contains(uint32_t);

/* First batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch1_adapter_contains(uint32_t);

/* First batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch1_adapter_contains(uint32_t);

/* First batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch1_adapter_contains(uint32_t);

/* First batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch1_adapter_contains(uint32_t);

/* Second batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch2_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch2_adapter_contains(uint32_t);

/* Third batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch3_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch3_adapter_contains(uint32_t);

/* Fourth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch4_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch4_adapter_contains(uint32_t);

/* Fifth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch5_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch5_adapter_contains(uint32_t);

/* Sixth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch6_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch6_adapter_contains(uint32_t);

/* Seventh batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch7_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch7_adapter_contains(uint32_t);

/* Eighth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch8_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch8_adapter_contains(uint32_t);

/* Ninth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch9_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch9_adapter_contains(uint32_t);

/* Tenth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch10_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch10_adapter_contains(uint32_t);

/* Eleventh batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch11_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch11_adapter_contains(uint32_t);

/* Twelfth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch12_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch12_adapter_contains(uint32_t);

/* Thirteenth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch13_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch13_adapter_contains(uint32_t);

/* Fourteenth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch14_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch14_adapter_contains(uint32_t);

/* Fifteenth batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch15_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch15_adapter_contains(uint32_t);

/* 16th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch16_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch16_adapter_contains(uint32_t);

/* 17th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch17_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch17_adapter_contains(uint32_t);

/* 18th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch18_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch18_adapter_contains(uint32_t);

/* 19th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch19_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch19_adapter_contains(uint32_t);

/* 20th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch20_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch20_adapter_contains(uint32_t);

/* 21th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch21_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch21_adapter_contains(uint32_t);

/* 22th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch22_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch22_adapter_contains(uint32_t);

/* 23th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch23_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch23_adapter_contains(uint32_t);

/* 24th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch24_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch24_adapter_contains(uint32_t);

/* 25th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch25_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch25_adapter_contains(uint32_t);

/* 26th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch26_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch26_adapter_contains(uint32_t);

/* 27th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch27_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch27_adapter_contains(uint32_t);

/* 27th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch27_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch27_adapter_contains(uint32_t);

/* 28th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch28_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch28_adapter_contains(uint32_t);

/* 29th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch29_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch29_adapter_contains(uint32_t);

/* 30th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch30_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch30_adapter_contains(uint32_t);

/* 31th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch31_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch31_adapter_contains(uint32_t);

/* 32th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch32_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch32_adapter_contains(uint32_t);

/* 33th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch33_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch33_adapter_contains(uint32_t);

/* 34th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch34_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch34_adapter_contains(uint32_t);

/* 35th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch35_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch35_adapter_contains(uint32_t);

/* 36th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch36_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch36_adapter_contains(uint32_t);

/* 37th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch37_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch37_adapter_contains(uint32_t);

/* 38th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch38_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch38_adapter_contains(uint32_t);

/* 39th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch39_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch39_adapter_contains(uint32_t);

/* 40th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch40_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch40_adapter_contains(uint32_t);

/* 41th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch41_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch41_adapter_contains(uint32_t);

/* 42th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch42_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch42_adapter_contains(uint32_t);

/* 43th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch43_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch43_adapter_contains(uint32_t);

/* 44th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch44_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch44_adapter_contains(uint32_t);

/* 45th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch45_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch45_adapter_contains(uint32_t);

/* 46th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch46_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch46_adapter_contains(uint32_t);

/* 47th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch47_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch47_adapter_contains(uint32_t);

/* 48th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch48_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch48_adapter_contains(uint32_t);

/* 49th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch49_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch49_adapter_contains(uint32_t);

/* 50th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch50_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch50_adapter_contains(uint32_t);

/* 51th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch51_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch51_adapter_contains(uint32_t);

/* 52th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch52_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch52_adapter_contains(uint32_t);

/* 53th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch53_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch53_adapter_contains(uint32_t);

/* 54th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch54_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch54_adapter_contains(uint32_t);

/* 55th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch55_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch55_adapter_contains(uint32_t);

/* 56th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch56_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch56_adapter_contains(uint32_t);

/* 57th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch57_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch57_adapter_contains(uint32_t);

/* 58th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch58_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch58_adapter_contains(uint32_t);

/* 59th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch59_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch59_adapter_contains(uint32_t);

/* 60th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch60_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch60_adapter_contains(uint32_t);

/* 61th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch61_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch61_adapter_contains(uint32_t);

/* 62th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch62_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch62_adapter_contains(uint32_t);

/* 63th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch63_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch63_adapter_contains(uint32_t);

/* 64th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch64_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch64_adapter_contains(uint32_t);

/* 65th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch65_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch65_adapter_contains(uint32_t);

/* 66th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch66_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch66_adapter_contains(uint32_t);

/* 67th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch67_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch67_adapter_contains(uint32_t);

/* 68th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch68_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch68_adapter_contains(uint32_t);

/* 69th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch69_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch69_adapter_contains(uint32_t);

/* 70th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch70_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch70_adapter_contains(uint32_t);

/* 71th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch71_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch71_adapter_contains(uint32_t);

/* 72th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch72_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch72_adapter_contains(uint32_t);

/* 73th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch73_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch73_adapter_contains(uint32_t);

/* 74th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch74_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch74_adapter_contains(uint32_t);

/* 75th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch75_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch75_adapter_contains(uint32_t);

/* 76th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch76_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch76_adapter_contains(uint32_t);

/* 77th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch77_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch77_adapter_contains(uint32_t);

/* 78th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch78_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch78_adapter_contains(uint32_t);

/* 79th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch79_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch79_adapter_contains(uint32_t);

/* 80th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch80_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch80_adapter_contains(uint32_t);

/* 81th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch81_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch81_adapter_contains(uint32_t);

/* 82th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch82_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch82_adapter_contains(uint32_t);

/* 83th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch83_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch83_adapter_contains(uint32_t);

/* 84th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch84_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch84_adapter_contains(uint32_t);

/* 85th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch85_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch85_adapter_contains(uint32_t);

/* 86th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch86_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch86_adapter_contains(uint32_t);

/* 87th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch87_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch87_adapter_contains(uint32_t);

/* 88th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch88_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch88_adapter_contains(uint32_t);

/* 89th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch89_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch89_adapter_contains(uint32_t);

/* 90th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch90_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch90_adapter_contains(uint32_t);

/* 91th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch91_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch91_adapter_contains(uint32_t);

/* 92th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch92_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch92_adapter_contains(uint32_t);

/* 93th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch93_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch93_adapter_contains(uint32_t);

/* 94th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch94_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch94_adapter_contains(uint32_t);

/* 95th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch95_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch95_adapter_contains(uint32_t);

/* 96th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch96_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch96_adapter_contains(uint32_t);

/* 97th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch97_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch97_adapter_contains(uint32_t);

/* 98th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch98_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch98_adapter_contains(uint32_t);

/* 99th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch99_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch99_adapter_contains(uint32_t);

/* 100th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch100_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch100_adapter_contains(uint32_t);

/* 101th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch101_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch101_adapter_contains(uint32_t);

/* 102th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch102_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch102_adapter_contains(uint32_t);

/* 103th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch103_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch103_adapter_contains(uint32_t);

/* 104th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch104_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch104_adapter_contains(uint32_t);

/* 105th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch105_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch105_adapter_contains(uint32_t);

/* 106th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch106_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch106_adapter_contains(uint32_t);

/* 107th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch107_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch107_adapter_contains(uint32_t);

/* 108th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch108_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch108_adapter_contains(uint32_t);

/* 109th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch109_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch109_adapter_contains(uint32_t);

/* 110th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch110_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch110_adapter_contains(uint32_t);

/* 111th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch111_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch111_adapter_contains(uint32_t);

/* 112th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch112_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch112_adapter_contains(uint32_t);

/* 113th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch113_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch113_adapter_contains(uint32_t);

/* 114th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch114_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch114_adapter_contains(uint32_t);

/* 115th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch115_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch115_adapter_contains(uint32_t);

/* 116th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch116_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch116_adapter_contains(uint32_t);

/* 117th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch117_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch117_adapter_contains(uint32_t);

/* 118th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch118_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch118_adapter_contains(uint32_t);

/* 119th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch119_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch119_adapter_contains(uint32_t);

/* 120th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch120_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch120_adapter_contains(uint32_t);

/* 121th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch121_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch121_adapter_contains(uint32_t);

/* 122th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch122_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch122_adapter_contains(uint32_t);

/* 123th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch123_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch123_adapter_contains(uint32_t);

/* 124th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch124_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch124_adapter_contains(uint32_t);

/* 125th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch125_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch125_adapter_contains(uint32_t);

/* 126th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch126_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch126_adapter_contains(uint32_t);

/* 127th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch127_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch127_adapter_contains(uint32_t);

/* 128th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch128_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch128_adapter_contains(uint32_t);

/* 129th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch129_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch129_adapter_contains(uint32_t);

/* 130th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch130_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch130_adapter_contains(uint32_t);

/* 131th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch131_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch131_adapter_contains(uint32_t);

/* 132th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch132_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch132_adapter_contains(uint32_t);

/* 133th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch133_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch133_adapter_contains(uint32_t);

/* 134th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch134_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch134_adapter_contains(uint32_t);

/* 135th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch135_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch135_adapter_contains(uint32_t);

/* 136th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch136_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch136_adapter_contains(uint32_t);

/* 137th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch137_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch137_adapter_contains(uint32_t);

/* 138th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch138_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch138_adapter_contains(uint32_t);

/* 139th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch139_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch139_adapter_contains(uint32_t);

/* 140th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch140_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch140_adapter_contains(uint32_t);

/* 141th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch141_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch141_adapter_contains(uint32_t);

/* 142th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch142_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch142_adapter_contains(uint32_t);

/* 143th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch143_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch143_adapter_contains(uint32_t);

/* 144th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch144_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch144_adapter_contains(uint32_t);

/* 145th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch145_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch145_adapter_contains(uint32_t);

/* 146th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch146_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch146_adapter_contains(uint32_t);

/* 147th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch147_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch147_adapter_contains(uint32_t);

/* 148th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch148_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch148_adapter_contains(uint32_t);

/* 149th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch149_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch149_adapter_contains(uint32_t);

/* 150th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch150_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch150_adapter_contains(uint32_t);

/* 151th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch151_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch151_adapter_contains(uint32_t);

/* 152th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch152_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch152_adapter_contains(uint32_t);

/* 153th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch153_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch153_adapter_contains(uint32_t);

/* 154th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch154_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch154_adapter_contains(uint32_t);

/* 155th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch155_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch155_adapter_contains(uint32_t);

/* 156th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch156_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch156_adapter_contains(uint32_t);

/* 157th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch157_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch157_adapter_contains(uint32_t);

/* 158th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch158_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch158_adapter_contains(uint32_t);

/* 159th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch159_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch159_adapter_contains(uint32_t);

/* 160th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch160_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch160_adapter_contains(uint32_t);

/* 161th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch161_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch161_adapter_contains(uint32_t);

/* 162th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch162_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch162_adapter_contains(uint32_t);

/* 163th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch163_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch163_adapter_contains(uint32_t);

/* 164th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch164_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch164_adapter_contains(uint32_t);

/* 165th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch165_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch165_adapter_contains(uint32_t);

/* 166th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch166_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch166_adapter_contains(uint32_t);

/* 167th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch167_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch167_adapter_contains(uint32_t);

/* 168th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch168_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch168_adapter_contains(uint32_t);

/* 169th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch169_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch169_adapter_contains(uint32_t);

/* 170th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch170_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch170_adapter_contains(uint32_t);

/* 171th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch171_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch171_adapter_contains(uint32_t);

/* 172th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch172_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch172_adapter_contains(uint32_t);

/* 173th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch173_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch173_adapter_contains(uint32_t);

/* 174th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch174_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch174_adapter_contains(uint32_t);

/* 175th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch175_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch175_adapter_contains(uint32_t);

/* 176th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch176_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch176_adapter_contains(uint32_t);

/* 177th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch177_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch177_adapter_contains(uint32_t);

/* 178th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch178_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch178_adapter_contains(uint32_t);

/* 179th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch179_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch179_adapter_contains(uint32_t);

/* 180th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch180_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch180_adapter_contains(uint32_t);

/* 181th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch181_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch181_adapter_contains(uint32_t);

/* 182th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch182_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch182_adapter_contains(uint32_t);

/* 183th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch183_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch183_adapter_contains(uint32_t);

/* 184th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch184_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch184_adapter_contains(uint32_t);

/* 185th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch185_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch185_adapter_contains(uint32_t);

/* 186th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch186_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch186_adapter_contains(uint32_t);

/* 187th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch187_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch187_adapter_contains(uint32_t);

/* 188th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch188_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch188_adapter_contains(uint32_t);

/* 189th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch189_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch189_adapter_contains(uint32_t);

/* 190th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch190_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch190_adapter_contains(uint32_t);

/* 191th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch191_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch191_adapter_contains(uint32_t);

/* 192th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch192_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch192_adapter_contains(uint32_t);

/* 193th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch193_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch193_adapter_contains(uint32_t);

/* 194th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch194_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch194_adapter_contains(uint32_t);

/* 195th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch195_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch195_adapter_contains(uint32_t);

/* 196th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch196_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch196_adapter_contains(uint32_t);

/* 197th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch197_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch197_adapter_contains(uint32_t);

/* 198th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch198_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch198_adapter_contains(uint32_t);

/* 199th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch199_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch199_adapter_contains(uint32_t);

/* 200th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch200_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch200_adapter_contains(uint32_t);

/* 201th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch201_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch201_adapter_contains(uint32_t);

/* 202th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch202_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch202_adapter_contains(uint32_t);

/* 203th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch203_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch203_adapter_contains(uint32_t);

/* 204th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch204_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch204_adapter_contains(uint32_t);

/* 205th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch205_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch205_adapter_contains(uint32_t);

/* 206th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch206_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch206_adapter_contains(uint32_t);

/* 207th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch207_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch207_adapter_contains(uint32_t);

/* 208th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch208_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch208_adapter_contains(uint32_t);

/* 209th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch209_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch209_adapter_contains(uint32_t);

/* 210th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch210_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch210_adapter_contains(uint32_t);

/* 211th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch211_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch211_adapter_contains(uint32_t);

/* 212th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch212_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch212_adapter_contains(uint32_t);

/* 213th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch213_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch213_adapter_contains(uint32_t);

/* 214th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch214_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch214_adapter_contains(uint32_t);

/* 215th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch215_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch215_adapter_contains(uint32_t);

/* 216th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch216_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch216_adapter_contains(uint32_t);

/* 217th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch217_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch217_adapter_contains(uint32_t);

/* 218th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch218_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch218_adapter_contains(uint32_t);

/* 219th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch219_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch219_adapter_contains(uint32_t);

/* 220th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch220_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch220_adapter_contains(uint32_t);

/* 221th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch221_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch221_adapter_contains(uint32_t);

/* 222th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch222_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch222_adapter_contains(uint32_t);

/* 223th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch223_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch223_adapter_contains(uint32_t);

/* 224th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch224_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch224_adapter_contains(uint32_t);

/* 225th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch225_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch225_adapter_contains(uint32_t);

/* 226th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch226_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch226_adapter_contains(uint32_t);

/* 227th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch227_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch227_adapter_contains(uint32_t);

/* 228th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch228_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch228_adapter_contains(uint32_t);

/* 229th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch229_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch229_adapter_contains(uint32_t);

/* 230th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch230_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch230_adapter_contains(uint32_t);

/* 231th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch231_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch231_adapter_contains(uint32_t);

/* 232th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch232_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch232_adapter_contains(uint32_t);

/* 233th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch233_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch233_adapter_contains(uint32_t);

/* 234th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch234_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch234_adapter_contains(uint32_t);

/* 235th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch235_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch235_adapter_contains(uint32_t);

/* 236th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch236_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch236_adapter_contains(uint32_t);

/* 237th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch237_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch237_adapter_contains(uint32_t);

/* 238th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch238_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch238_adapter_contains(uint32_t);

/* 239th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch239_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch239_adapter_contains(uint32_t);

/* 240th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch240_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch240_adapter_contains(uint32_t);

/* 241th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch241_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch241_adapter_contains(uint32_t);

/* 242th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch242_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch242_adapter_contains(uint32_t);

/* 243th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch243_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch243_adapter_contains(uint32_t);

/* 244th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch244_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch244_adapter_contains(uint32_t);

/* 245th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch245_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch245_adapter_contains(uint32_t);

/* 246th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch246_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch246_adapter_contains(uint32_t);

/* 247th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch247_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch247_adapter_contains(uint32_t);

/* 248th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch248_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch248_adapter_contains(uint32_t);

/* 249th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch249_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch249_adapter_contains(uint32_t);

/* 250th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch250_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch250_adapter_contains(uint32_t);

/* 251th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch251_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch251_adapter_contains(uint32_t);

/* 252th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch252_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch252_adapter_contains(uint32_t);

/* 253th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch253_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch253_adapter_contains(uint32_t);

/* 254th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch254_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch254_adapter_contains(uint32_t);

/* 255th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch255_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch255_adapter_contains(uint32_t);

/* 256th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch256_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch256_adapter_contains(uint32_t);

/* 257th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch257_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch257_adapter_contains(uint32_t);

/* 258th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch258_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch258_adapter_contains(uint32_t);

/* 259th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch259_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch259_adapter_contains(uint32_t);

/* 260th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch260_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch260_adapter_contains(uint32_t);

/* 261th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch261_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch261_adapter_contains(uint32_t);

/* 262th batch of off-inventory entries translated from the image (no corpora). */
int vf3_away_batch262_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_away_batch262_adapter_contains(uint32_t);
int vf3_boot_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_boot_adapter_contains(uint32_t);
int vf3_boot_rte_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_boot_rte_adapter_contains(uint32_t);
/* The off-inventory entry the boot reached through a function pointer
 * (0x8C0AE97E): the Ghidra inventory never named it and no bsr points at it,
 * so the router had nowhere to send the call. */
int vf3_offinv_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_offinv_adapter_contains(uint32_t);
/* The second off-inventory entry the boot reached through a function pointer
 * (0x8C07AC6A). */
int vf3_offinv_b02_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_offinv_b02_adapter_contains(uint32_t);
/* The third off-inventory entry the boot reached through a function pointer
 * (0x8C0AAEBA).  Five modules call it; none owned it. */
int vf3_offinv_b03_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_offinv_b03_adapter_contains(uint32_t);
/* The fourth off-inventory entry, the one the boot reached with the pad's
 * button held down (0x8C0597BA). */
int vf3_offinv_b04_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_offinv_b04_adapter_contains(uint32_t);
vf3_family_hook_fn vf3_family_override, vf3_family_missing, vf3_family_fail;
vf3_family_obs_fn vf3_family_enter, vf3_family_leave;
vf3_family_obs_fn vf3_family_tail_enter;
/* Alias handoff between the generated adapters.  The router masks the entry PC
 * to 29 bits, so the 0x0c/0x8c/0xac mirror the callee runs under is passed
 * out of band: the caller sets these two words before it hands control over. */
uint32_t vf3_matrix_call_alias=0u;
uint32_t vf3_matrix_call_alias_pc=0xffffffffu;
static int vf3_matrix_family_core(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
    uint32_t audio_alias=(entry&0x80000000u)?0x8c000000u:0x0c000000u;
    const uint32_t raw_entry = entry;
    const uint32_t queue=0x0C19D2E4u;
    entry&=0x1FFFFFFFu;
    if(!vf3_fpu_supported(FPSCR)) return 0;
    /* A jsr through a null pointer traps on the SH-4.  The emulator records the
     * trap as the end of the specimen, so the C side has to treat the null
     * target as "the call landed and nothing else happened" instead of an
     * unimplemented helper (docs/re/remaining_work_plan.md, T1.5).
     *
     * The caller checks s->pc against the jsr's return address after the call
     * returns; leaving s->pc untouched would re-dispatch to the null target
     * forever.  The PR already holds that return address (the generated code
     * stores it before the call), so hand it back and let the call unwind. */
    if(entry==0u) { s->pc=s->v[16]&0x1FFFFFFFu; return 1; }
    if(entry==0x0c085ca4u) return vf3_profile_clear_c(s,ram);
    if(entry==0x0c095178u) return vf3_actor_profile_pair_c(s,ram);
    if(entry==0x0c0885c4u) return vf3_motion_settle_c(s,ram);
    if(entry==0x0c07b6f4u) return vf3_command_retire_c(s,ram);
    if(entry==0x0c08c054u) return vf3_event_admission_c(s,ram);
    if(entry==0x0c0860c2u) return vf3_size_profile_init_c(s,ram);
    switch(entry) {
    case 0x0c0a4664u: case 0x0c0a4d3cu: case 0x0c0a5758u:
    case 0x0c0a5b50u: case 0x0c0a5d98u: case 0x0c0a3e1eu:
    case 0x0c0a52ecu: case 0x0c0a4410u: case 0x0c0a423au:
    case 0x0c0a4b5eu: case 0x0c0a61fau: case 0x0c0a40acu:
    case 0x0c0a486eu: case 0x0c0a49e2u: case 0x0c0a4efcu:
    case 0x0c0a5068u: case 0x0c0a5f52u: case 0x0c0a609au:
        return vf3_actor_table_literal_c(entry,s,ram);
    default: break;
    }
    if(entry==0x0c0a575cu) return vf3_actor_table_apply_c(s,ram);
    if(entry==0x0c0a3242u||entry==0x0c0a3504u||entry==0x0c0a38aeu||entry==0x0c0a3af2u)
        return vf3_actor_table_family_c(entry,s,ram);
    if(entry==0x0c0993e0u) return vf3_scene_input_transition_c(s,ram);
    if(entry==0x0c099540u||entry==0x0c099560u) return vf3_scene_replay_transition_c(entry,s,ram);
    if(entry==0x0c0a91dau) return vf3_replay_pair_reset_c(s,ram);
    if(entry==0x0c0a92c8u) return vf3_replay_action_reset_c(s,ram);
    if(entry==0x0c0a9444u) return vf3_replay_orientation_reset_c(s,ram);
    if(entry==0x0c098c62u) {
        const uint32_t alias = vf3_matrix_call_alias_pc == entry
            ? vf3_matrix_call_alias : raw_entry;
        return vf3_scene_round_decision_c(s,ram,alias & 0xe0000000u);
    }
    if(entry==0x0c09d138u) return vf3_result_statistics_c(s,ram);
    if(entry==0x0c0698ecu) return vf3_result_record_entry_c(s,ram);
    if(entry==0x0c0c3210u) return vf3_selection_unlock_c(s,ram);
    if(entry==0x0c08a61cu) return vf3_scene_indicator(s,ram);
    if(entry==0x0c0c9d04u) return vf3_random_fraction(s,ram);
    if(entry==0x0c045e4eu || entry==0x0c0801deu)
        return vf3_advance_client_wrappers(entry,s,ram);
    if(entry==0x0c07abf8u) return vf3_resource_index_reset(s,ram);
    if(entry==0x0c0a8d58u || entry==0x0c0a8d5cu)
        return vf3_motion_descriptor_command(entry,s,ram);
    if(entry==0x0c0a94d0u) return vf3_motion_frame_c(s,ram,audio_alias);
    if(entry==0x0c09af6cu) return vf3_controller_merge_c(s,ram,audio_alias);
    if(entry==0x0c09b006u) return vf3_controller_port_c(s,ram,audio_alias);
    if(entry==0x0c09afc0u) return vf3_controller_secondary_c(s,ram,audio_alias);
    if(entry==0x0c0ca8c0u) return vf3_geometry_angles_c(s,ram,audio_alias);
    if(entry==0x0c09f6fcu) return vf3_angle_wrap_c(s,ram,audio_alias);
    if(entry==0x0c05865cu) return vf3_packed_direction_c(s,ram,audio_alias);
    if(entry==0x0c058a5cu) return vf3_clipped_vertices_c(s,ram,audio_alias);
    if(entry==0x0c03d9b0u) return vf3_project_point_c(s,ram,audio_alias);
    if(entry==0x0c06e056u) return vf3_polygon_hit_c(s,ram,audio_alias);
    if(entry==0x0c09fefeu) return vf3_scene_insert_c(s,ram);
    if(entry==0x0c0a0aecu) return vf3_contact_frame_c(s,ram);
    if(entry==0x0c0a07e4u) return vf3_contact_init_c(s,ram);
    if(entry==0x0c0c0bf4u) return vf3_contact_history_c(s,ram);
    if(entry==0x0c0a7be2u) return vf3_round_score_c(s,ram);
    if(entry==0x0c09a0a8u) return vf3_round_transition_c(s,ram);
    if(entry==0x0c0c95f4u) return vf3_settings_menu_c(s,ram);
    if(entry==0x0c05d424u) return vf3_render_lanes_c(s,ram);
    if(entry==0x0c0a87fcu) return vf3_replay_history_c(s,ram);
    if(entry==0x0c0a86acu) return vf3_history_scan_c(s,ram);
    if(entry==0x0c0a8e18u) return vf3_replay_callback_c(s,ram);
    if(entry==0x0c0a8370u) return vf3_replay_initializer_c(s,ram);
    if(entry==0x0c0a8f8cu) return vf3_replay_interpolate_c(s,ram);
    if(entry==0x0c098b3cu) return vf3_round_clock_c(s,ram);
    if(entry==0x0c099194u) return vf3_scene_replay_flow_c(s,ram);
    if(entry==0x0c091eb8u) return vf3_actor_history_run_c(s,ram);
    if(entry==0x0c097ff4u) return vf3_scene_end_predicate_c(s,ram);
    if(entry==0x0c0a8908u) return vf3_replay_round_clear_c(s,ram);
    if(entry==0x0c0968d0u) return vf3_scene_primary_dispatch_c(s,ram);
    if(entry==0x0c096d3cu) return vf3_scene_secondary_dispatch_c(s,ram);
    if(entry==0x0c096f70u) return vf3_intro_logo_wait_c(s,ram);
    if(entry==0x0c096f98u) return vf3_intro_demo_start_c(s,ram);
    if(entry==0x0c09690au) return vf3_intro_actor_activate_c(s,ram);
    if(entry==0x0c097040u) return vf3_intro_demo_loop_c(s,ram);
    if(entry==0x0c0c61a8u) return vf3_scene_event_dispatch_c(s,ram);
    if(entry==0x0c035c60u) return vf3_scene_object_dispatch_c(s,ram);
    if(entry==0x0c034848u) return vf3_scene_object_current_set_c(s,ram);
    if(entry==0x0c03513au) return vf3_scene_object_method_enumerate_c(s,ram);
    if(entry==0x0c0355cau) return vf3_scene_object_flag_value_c(s,ram);
    if(entry==0x0c0357bcu) return vf3_scene_object_transfer_c(s,ram);
    if(entry==0x0c096864u) return vf3_scene_priv_tail_c(s,ram);
    if(entry==0x0c035ca4u) return vf3_object_vtbl_dispatch_c(s,ram);
    if(entry==0x0c035bc6u) return vf3_scene_clear_c(s,ram);
    if(entry==0x0c0371e6u) return vf3_matrix_op_jump_c(s,ram);
    if(entry==0x0c035a4eu) return vf3_scene_validate_c(s,ram);
    if(entry==0x0c03571cu) return vf3_scene_box_grow_c(s,ram);
    if(entry==0x0c035bf2u) return vf3_scene_object_method_dispatch_c(s,ram,52);
    if(entry==0x0c035b32u) return vf3_scene_object_method_dispatch_c(s,ram,24);
    if(entry==0x0c04379cu) return vf3_scene_object_enumerate_c(s,ram);
    if(entry==0x0c0431dau) return vf3_scene_object_buffer_prepare_c(s,ram);
    if(entry==0x0c04308cu) return vf3_scene_dispatch_vector_c(s,ram);
    if(entry==0x0c0a7f5au) return vf3_scene_event_object_callback_c(s,ram);
    if(entry==0x0c050e8au) return vf3_cache_line_invalidate_c(s,ram);
    if(entry==0x0c050ee6u) return vf3_cache_range_maintenance_c(s,ram);
    if(entry==0x0c050c60u) return vf3_cache_range_writeback_c(s,ram);
    if(entry==0x0c0510b0u) return vf3_cache_frame_epilogue_c(s,ram);
    if(entry==0x0c043592u || entry==0x0c04356eu) return vf3_scene_object_string_match_c(s,ram,entry);
    if(entry==0x0c04360au) return vf3_scene_object_string_hash_c(s,ram);
    if(entry==0x0c0350deu) return vf3_scene_object_initialize_c(s,ram);
    if(entry==0x0c09705eu) return vf3_round_retire_c(s,ram);
    if(entry==0x0c096d5eu) return vf3_scene_activate_predicate_c(s,ram);
    if(entry==0x0c0a9244u||entry==0x0c0a926au) return vf3_replay_ready_marker_c(entry,s,ram);
    if(entry==0x0c0994fau||entry==0x0c099504u) return vf3_replay_completion_status_c(entry,s,ram);
    if(entry==0x0c0993e0u) return vf3_replay_wait_c(s,ram);
    if(entry==0x0c08acc0u) return vf3_timed_boundary_effect_c(s,ram);
    if(entry==0x0c08f632u) return vf3_list_interpolate_c(s,ram);
    if(entry==0x0c08f4aeu) return vf3_list_move_head_c(s,ram);
    if(entry==0x0c08f582u) return vf3_cubic_channel_c(s,ram);
    if(entry==0x0c087e04u) return vf3_geometry_callback_c(s,ram);
    if(entry==0x0c0570e0u || entry==0x0c057480u || entry==0x0c057860u ||
       entry==0x0c057c60u || entry==0x0c057fa0u)
        return vf3_clip_strip_c(entry,s,ram);
    if(vf3_clip_strip_writers_adapter_contains(entry))
        return vf3_clip_strip_writers_adapter(entry,s,ram);
    if(entry==0x0c05152cu||entry==0x0c051918u||entry==0x0c051c2cu||entry==0x0c051f50u||
       entry==0x0c05228cu||entry==0x0c0525c0u||entry==0x0c05291cu||entry==0x0c052c34u)
        return vf3_clip_triangle_c(entry,s,ram);
    if(entry==0x0c0a9036u) return vf3_replay_record_c(s,ram);
    if(entry==0x0c0a83c2u) return vf3_history_record_c(s,ram);
    if(entry==0x0c0c0ebau||entry==0x0c0c0f60u) return vf3_contact_history_helpers_c(entry,s,ram);
    if(entry==0x0c0a6dbau) return vf3_aggregate_frame_c(s,ram);
    if(entry==0x0c0cb65au) return vf3_radial_wrapper_c(s,ram,audio_alias);
    if(entry==0x0c0cb51eu) return vf3_ring_bound_c(s,ram,audio_alias);
    if(entry==0x0c0cb67au) return vf3_radial_bound_c(s,ram,audio_alias);
    if(entry==0x0c0a6ff8u) return vf3_vector_sum_c(s,ram,audio_alias);
    if(entry==0x0c0ca838u || entry==0x0c0ca894u)
        return vf3_geometry_intersections_c(entry,s,ram,audio_alias);
    /* Resource workers execute through the uncached 0x0c alias. Capture
     * inventory keys use 0x8c even for these original 0x0c invocations. */
    if(entry==0x0c04bd62u) return vf3_task_driver_c(s,ram,0x0c000000u);
    if(entry==0x0c053d7cu) return vf3_task_driver_poll_c(s,ram);
    if(s->task_driver && entry==0x0c054454u)
        return vf3_task_driver_restore_c(s,ram);
    if(s->task_driver && entry==0x0c04bc52u)
        return vf3_task_driver_retire_c(s,ram);
    if(s->task_driver && (entry==0x0c053d8cu || entry==0x0c04bd5eu || entry==0x0c04bd20u))
        return vf3_task_driver_yield_c(entry,s,ram);
    if(entry==0x0c0af37cu || entry==0x0c0af38cu)
        return vf3_script_position_command(entry,s,ram);
    if(entry==0x0c0af448u || entry==0x0c0af44eu || entry==0x0c0af608u || entry==0x0c0af610u)
        return vf3_script_scale_command(entry,s,ram);
    if(entry==0x0c05f28au || entry==0x0c05f294u)
        return vf3_texture_storage(entry,s,ram);
    if(entry==0x0c05f0b8u) return vf3_texture_size_class(s,ram);
    if(entry==0x0c09517au || entry==0x0c09518cu)
        return vf3_motion_model_selection(entry,s,ram);
    if(entry==0x0c09528cu || entry==0x0c0952a4u)
        return vf3_model_render_fields(entry,s,ram);
    if(entry==0x0c056c66u) return vf3_vertex_weight_curve(s,ram);
    if(entry==0x0c051b58u) return vf3_plain_weight_vertex_c(s,ram);
    if(entry==0x0c0517a0u||entry==0x0c0517b8u||entry==0x0c05174cu||
       entry==0x0c051ea0u||entry==0x0c051ecau||entry==0x0c051e4cu||
       entry==0x0c052518u||entry==0x0c052540u||entry==0x0c0524acu||
       entry==0x0c052b94u||entry==0x0c052bbau||entry==0x0c052b3cu||
       entry==0x0c052eb4u||entry==0x0c052ecau||entry==0x0c052e54u)
        return vf3_clip_attributes_c(entry,s,ram);
    if(entry==0x0c051b74u || entry==0x0c0521acu || entry==0x0c052824u)
        return vf3_weighted_vertex(entry,s,ram);
    if(vf3_record_pool_adapter_contains(entry))
        return vf3_record_pool_adapter(entry,s,ram);
    if(vf3_indexed_vertex_adapter_contains(entry))
        return vf3_indexed_vertex_adapter(entry,s,ram);
    if(vf3_object_pool_adapter_contains(entry))
        return vf3_object_pool_adapter(entry,s,ram);
    if(entry==0x0c059400u) return vf3_task_callback_select(entry,s,ram);
    if(entry==0x0c0af1a4u) return vf3_motion_flag_command(s,ram);
    if(entry==0x0c05caceu || entry==0x0c061ba8u || entry==0x0c05c90eu)
        return vf3_resource_ranges(entry,s,ram);
    if(entry==0x0c06c52au || entry==0x0c06cea2u)
        return vf3_task_text_command(entry,s,ram);
    if(vf3_motion_style_adapter_contains(entry))
        return vf3_motion_style_adapter(entry,s,ram);
    if(vf3_motion_initialize_adapter_contains(entry))
        return vf3_motion_initialize_adapter(entry,s,ram);
    if(vf3_motion_group_adapter_contains(entry))
        return vf3_motion_group_adapter(entry,s,ram);
    if(vf3_percentage_aux_adapter_contains(entry))
        return vf3_percentage_aux_adapter(entry,s,ram);
    if(vf3_percentage_family_adapter_contains(entry))
        return vf3_percentage_family_adapter(entry,s,ram);
    switch(entry) {
    case 0x0c040fa4: return vf3_audio_channels_c(s,ram);
    case 0x0c0c5d86: return vf3_audio_submission_c(s,ram);
    case 0x0c0ca05c: return vf3_audio_style_c(s,ram);
    case 0x0c04013c: return vf3_audio_dma_busy_c(s,ram);
    case 0x0c040154: return vf3_audio_channel_check_c(s,ram);
    case 0x0c0400c0: return vf3_audio_dma_submit_c(s,ram);
    case 0x0c040222: return vf3_audio_channel_setup_c(s,ram);
    case 0x0c0406b2: return vf3_audio_transfer_c(s,ram);
    case 0x0c098040: return vf3_audio_actor_clear_c(s,ram);
    case 0x0c040b7c: case 0x0c040b7e:
        return vf3_audio_encoder_c(s,ram,audio_alias,entry==0x0c040b7c);
    case 0x0c0c5c94: case 0x0c0c5ca2:
        return vf3_audio_request_c(s,ram,audio_alias,entry==0x0c0c5c94);
    case 0x0c0c9f54: return vf3_audio_input_c(s,ram,audio_alias);
    case 0x0c099060: return vf3_audio_fight_c(s,ram,audio_alias);
    case 0x0c040f1e:
    case 0x0c040c90: case 0x0c040c92: case 0x0c040d1c: case 0x0c040d20:
    case 0x0c040e24: case 0x0c040e28:
    case 0x0c040ec2: case 0x0c040ec6:
    case 0x0c041d04: case 0x0c041d06: case 0x0c041d7c: case 0x0c041d7e:
    case 0x0c041de0: case 0x0c041de2: case 0x0c041e58: case 0x0c041e5a:
    case 0x0c041ebc: case 0x0c041ebe: return vf3_command_encoders(entry,s,ram);
    default: break;
    }
    if(vf3_target_family_adapter_contains(entry))
        return vf3_target_family_adapter(entry,s,ram);
    if(vf3_target_extra_adapter_contains(entry))
        return vf3_target_extra_adapter(entry,s,ram);
    if(vf3_target_broad_adapter_contains(entry))
        return vf3_target_broad_adapter(entry,s,ram);
    if(vf3_target_extended_adapter_contains(entry))
        return vf3_target_extended_adapter(entry,s,ram);
    if(vf3_target_closure_step_contains(entry))
        return vf3_target_closure_step(entry,s,ram);
    if(vf3_target_scene_adapter_contains(entry))
        return vf3_target_scene_adapter(entry,s,ram);
    if(vf3_target_remaining_adapter_contains(entry))
        return vf3_target_remaining_adapter(entry,s,ram);
    if(vf3_target_retained_scene_adapter_contains(entry))
        return vf3_target_retained_scene_adapter(entry,s,ram);
    if(vf3_target_dependency_adapter_contains(entry))
        return vf3_target_dependency_adapter(entry,s,ram);
    if(vf3_target_record_adapter_contains(entry))
        return vf3_target_record_adapter(entry,s,ram);
    if(vf3_target_configuration_adapter_contains(entry))
        return vf3_target_configuration_adapter(entry,s,ram);
    if(vf3_target_action_selector_adapter_contains(entry))
        return vf3_target_action_selector_adapter(entry,s,ram);
    if(vf3_advance_controller_adapter_contains(entry))
        return vf3_advance_controller_adapter(entry,s,ram);
    if(vf3_advance_vector_adapter_contains(entry))
        return vf3_advance_vector_adapter(entry,s,ram);
    if(entry==0x0c076aa8 || entry==0x0c042fdc || entry==0x0c076b3c)
        return vf3_advance_state_helpers(entry,s,ram);
    if(entry==0x0c05d2d0 || entry==0x0c05d2dc)
        return vf3_continuation_input_controls(entry,s,ram);
    if(entry==0x0c062490 || entry==0x0c0624ba || entry==0x0c062524)
        return vf3_continuation_allocator_helpers(entry,s,ram);
    if(vf3_continuation_matrix_adapter_contains(entry))
        return vf3_continuation_matrix_adapter(entry,s,ram);
    if(vf3_advance_config_editors_contains(entry))
        return vf3_advance_config_editors(entry,s,ram);
    if(vf3_advance_client_helper_adapter_contains(entry))
        return vf3_advance_client_helper_adapter(entry,s,ram);
    if(vf3_advance_branch_adapter_contains(entry))
        return vf3_advance_branch_adapter(entry,s,ram);
    if(vf3_advance_medium_adapter_contains(entry))
        return vf3_advance_medium_adapter(entry,s,ram);
    if(vf3_advance_small_tail_adapter_contains(entry))
        return vf3_advance_small_tail_adapter(entry,s,ram);
    switch(entry) {
    case 0x0c04ff62: return vf3_advance_client_wrappers(entry,s,ram);
    case 0x0c04667a: case 0x0c0466a8: case 0x0c046730: case 0x0c04675e:
    case 0x0c04678c: case 0x0c046b08: case 0x0c076aec: case 0x0c0c5f52:
        return vf3_advance_client_wrappers(entry,s,ram);
    case 0x0c08559a: case 0x0c086372: case 0x0c087cf2: case 0x0c089fa8:
        return vf3_advance_record_render(entry,s,ram);
    case 0x0c06129c: return vf3_advance_dynamic_06129c(s,ram);
    case 0x0c05c7c6: return vf3_advance_resource_descriptor(s,ram);
    case 0x0c05c128: return vf3_advance_descriptor_flags(s,ram);
    case 0x0c07ad96: return vf3_advance_scene_entry_reset(s,ram);
    case 0x0c09abc4: return vf3_advance_scene_selector(s,ram);
    case 0x0c0a00b6: return vf3_advance_controller_adapter(entry,s,ram);
    case 0x0c06c4a2: case 0x0c08aa64:
        return vf3_advance_render_helpers(entry,s,ram);
    case 0x0c0376a0: case 0x0c03ada4: case 0x0c0469c0:
    case 0x0c04f304: case 0x0c0853a2: case 0x0c09a758:
        return vf3_advance_static_helpers(entry,s,ram);
    case 0x0c03c220: case 0x0c045ce6: case 0x0c045d3e:
    case 0x0c074788: case 0x0c0935ce: case 0x0c0c91ae:
        return vf3_advance_scene_commands(entry,s,ram);
    case 0x0c0cc2d6: return vf3_motion_record_init(s,ram);
    case 0x0c069624: return vf3_fight_angle(s,ram);
    case 0x0c06911c: case 0x0c06912a: return vf3_fight_mesh(entry,s,ram);
    case 0x0C03C940: case 0x0C03C880: case 0x0C03C6C0: {
        uint32_t out[37],xf[16];
        int ok=entry==0x0C03C940?vf3_sh4_c940(s->v,out,&XF(0),xf):
               entry==0x0C03C880?vf3_sh4_c880(s->v,out,&XF(0),xf):vf3_sh4_c6c0(s->v,out,&XF(0),xf);
        if(!ok) return 0;
        FPUL=R(4); memcpy(s->v,out,sizeof(out)); memcpy(&XF(0),xf,sizeof(xf)); break;
    }
    case 0x0C03C4F0: { /* Push current matrix; optionally load the next one. */
        R(3)=queue; swap_banks(s); FPSCR^=0x100000u;
        R(1)=rd(ram,queue+8,4); R(2)=rd(ram,queue,4); R(7)=R(1); R(1)+=64;
        R(6)=(uint32_t)(int32_t)(int16_t)R(2); R(2)=(uint32_t)(int32_t)(int16_t)(R(2)>>16);
        t(s,(int32_t)R(2)>(int32_t)R(6)); R(0)=R(17)&1u;
        for(int i=14;i>=0;i-=2) { R(1)-=width(s); store(s,ram,(unsigned)i,R(1)); }
        R(6)++; R(7)+=64; wr(ram,queue+8,R(7),4);
        t(s,R(4)==0); wr(ram,queue,R(6),2);
        if(!R(4)) FPSCR^=0x100000u;
        else {
            R(1)=4; t(s,(R(4)&4)==0);
            if(R(4)&4) { FPSCR^=0x100000u; for(unsigned i=0;i<16;++i) { load(s,ram,i,R(4)); R(4)+=width(s); } }
            else { for(unsigned i=0;i<16;i+=2) { load(s,ram,i,R(4)); R(4)+=width(s); } FPSCR^=0x100000u; }
        }
        swap_banks(s); break;
    }
    case 0x0C03C4A0: { /* Pop a matrix, clamping the stack cursor to zero. */
        R(3)=queue; t(s,(int32_t)R(4)>0); if(!(R(17)&1)) R(4)=1;
        R(6)=(uint32_t)(int32_t)(int16_t)rd(ram,queue,2);
        FPSCR^=0x100000u; R(2)=(uint32_t)(int32_t)(int16_t)rd(ram,queue+2,2);
        t(s,(int32_t)R(6)>=(int32_t)R(4)); R(6)-=R(4); if(!(R(17)&1)) R(6)=0;
        R(0)=R(17)&1; R(7)=rd(ram,queue+4,4); R(4)=R(6)<<6;
        t(s,(int32_t)R(6)>=(int32_t)R(2)); wr(ram,queue,R(6),2); R(7)+=R(4);
        if(!(R(17)&1)) wr(ram,queue+8,R(7),4);
        for(unsigned i=1;i<16;i+=2) { load(s,ram,i,R(7)); R(7)+=width(s); }
        FPSCR^=0x100000u; break;
    }
    case 0x0C03B620: /* Store current matrix in caller memory or stack slot. */
        t(s,R(4)==0); if(!R(4)) R(4)=rd(ram,queue+8,4);
        R(4)+=64; swap_banks(s);
        for(int i=15;i>=0;--i) { R(4)-=width(s); store(s,ram,(unsigned)i,R(4)); }
        swap_banks(s); R(0)=R(4); break;
    case 0x0C03BD80: /* Load a matrix. */
        t(s,R(4)==0); if(!R(4)) R(4)=rd(ram,queue+8,4);
        swap_banks(s);
        for(unsigned i=0;i<16;++i) { load(s,ram,i,R(4)); R(4)+=width(s); }
        swap_banks(s); break;
    case 0x0C03B530: { /* Copy, load, or store a matrix according to pointers. */
        t(s,R(4)==0); push(s,ram,R(14)); R(14)=R(5);
        if(!R(4)) {
            t(s,R(14)==0);
            if(R(14)) { R(3)=0x0C03BD80u; R(4)=R(14); R(14)=pop(s,ram); return vf3_matrix_family(R(3),s,ram); }
        } else {
            t(s,R(14)==0);
            if(!R(14)) { R(3)=0x0C03B620u; R(14)=pop(s,ram); return vf3_matrix_family(R(3),s,ram); }
            R(5)=R(4); R(4)=16; R(6)=R(14);
            do { load(s,ram,3,R(6)); R(6)+=width(s); --R(4); t(s,R(4)==0); store(s,ram,3,R(5)); R(5)+=4; } while(R(4));
        }
        R(14)=pop(s,ram); break;
    }
    case 0x0C03B450: case 0x0C03B4B0: /* Affine point/direction transform. */
        for(unsigned i=4;i<7;++i) { load(s,ram,i,R(4)); R(4)+=width(s); }
        FR(7)=entry==0x0C03B450?0x3F800000u:0;
        if(!transform(s,4)) return 0;
        R(5)+=12;
        for(int i=6;i>=4;--i) { R(5)-=width(s); store(s,ram,(unsigned)i,R(5)); } break;
    case 0x0C03B820: /* Extract translation. */
        R(4)+=12; swap_banks(s);
        for(int i=14;i>=12;--i) { R(4)-=width(s); store(s,ram,(unsigned)i,R(4)); }
        swap_banks(s); break;
    case 0x0C03CBD0: /* Set translation. */
        swap_banks(s); for(unsigned i=12;i<15;++i) { load(s,ram,i,R(4)); R(4)+=width(s); } swap_banks(s); break;
    case 0x0C03C610: /* Reflect the third basis vector. */
        for(unsigned i=8;i<12;++i) XF(i)^=0x80000000u; break;
    case 0x0C03CC60: /* Apply affine translation. */
        FR(7)=0x3F800000u; if(!transform(s,4)) return 0;
        FPSCR^=0x100000u; mov(s,13,4); mov(s,15,6); FPSCR^=0x100000u; break;
    case 0x0C03CC90: {
        push(s,ram,R(14)); R(14)=R(4); R(0)=8;
        load(s,ram,6,R(14)+8); R(0)=4; R(3)=0x0C03CC60u;
        load(s,ram,4,R(14)); load(s,ram,5,R(14)+4); R(14)=pop(s,ram);
        return vf3_matrix_family(R(3),s,ram);
    }
    case 0x0C03CCB0: /* Seed the rotational identity while retaining translation. */
        FPSCR^=0x100000u; FR(0)=0; FR(1)=0; FR(2)=0; FR(3)=0x3F800000u;
        mov(s,3,0); mov(s,7,0); mov(s,9,0); mov(s,13,0);
        FR(0)=0x3F800000u; mov(s,1,0); mov(s,11,0); mov(s,5,2); mov(s,15,2);
        FPSCR^=0x100000u; break;
    case 0x0C03C970: /* Rotate using sine/cosine already held in FR4/FR5. */
        mov(s,1,4); FR(4)^=0x80000000u; mov(s,0,5); FR(2)=0; FR(3)=0;
        if(!transform(s,0)) return 0; FR(6)=0; FR(7)=0; if(!transform(s,4)) return 0;
        FPSCR^=0x100000u; mov(s,1,0); mov(s,3,2); mov(s,5,4); mov(s,7,6); FPSCR^=0x100000u; break;
    case 0x0C03C0E0: { /* Multiply an input matrix by XF, preserving caller FR12..15. */
        for(int i=15;i>=13;--i) { R(15)-=width(s); store(s,ram,(unsigned)i,R(15)); }
        FPUL=FR(12);
        for(unsigned base=0;base<16;base+=4) {
            for(unsigned i=base;i<base+4;++i) { load(s,ram,i,R(4)); R(4)+=width(s); }
            if(!transform(s,base)) return 0;
        }
        swap_banks(s); FR(12)=FPUL;
        for(unsigned i=13;i<16;++i) { load(s,ram,i,R(15)); R(15)+=width(s); } break;
    }
    default:
        /* Ownership is selected before execution; failed calls never retry. */
        /* c102 owns the literal-pool family (0x8c058780/84/88/8c) and the
         * corner-block helper 0x8c0512dc; c95 walked into them as well and
         * claims them, so c102 has to sit ahead of it to win its own roots. */
        if(vf3_c105_adapter_contains(entry)) return vf3_c105_adapter(entry,s,ram);
        if(vf3_c103_adapter_contains(entry)) return vf3_c103_adapter(entry,s,ram);
        if(vf3_c102_adapter_contains(entry)) return vf3_c102_adapter(entry,s,ram);
        if(vf3_c95_adapter_contains(entry)) return vf3_c95_adapter(entry,s,ram);
        if(vf3_c96_adapter_contains(entry)) return vf3_c96_adapter(entry,s,ram);
        if(vf3_c97_adapter_contains(entry)) return vf3_c97_adapter(entry,s,ram);
if(vf3_c98_adapter_contains(entry)) return vf3_c98_adapter(entry,s,ram);
if(vf3_c99_adapter_contains(entry)) return vf3_c99_adapter(entry,s,ram);
if(vf3_c101_adapter_contains(entry)) return vf3_c101_adapter(entry,s,ram);
        if(vf3_9970a_adapter_contains(entry)) return vf3_9970a_adapter(entry,s,ram);
        if(vf3_09b_adapter_contains(entry)) return vf3_09b_adapter(entry,s,ram);
        if(vf3_0a67_adapter_contains(entry)) return vf3_0a67_adapter(entry,s,ram);
        if(vf3_03ae_adapter_contains(entry)) return vf3_03ae_adapter(entry,s,ram);
        if(vf3_0c4d_adapter_contains(entry)) return vf3_0c4d_adapter(entry,s,ram);
        if(vf3_0898_adapter_contains(entry)) return vf3_0898_adapter(entry,s,ram);
        if(vf3_c80_adapter_contains(entry)) return vf3_c80_adapter(entry,s,ram);
        if(vf3_c81_adapter_contains(entry)) return vf3_c81_adapter(entry,s,ram);
        if(vf3_c82_adapter_contains(entry)) return vf3_c82_adapter(entry,s,ram);
        if(vf3_c90_adapter_contains(entry)) return vf3_c90_adapter(entry,s,ram);
        if(vf3_c90b_adapter_contains(entry)) return vf3_c90b_adapter(entry,s,ram);
        if(vf3_camera_mode23_recovery_contains(entry)) return vf3_camera_mode23_recovery(entry,s,ram);
        if(vf3_c90d_adapter_contains(entry)) return vf3_c90d_adapter(entry,s,ram);
        if(vf3_c90e_adapter_contains(entry)) return vf3_c90e_adapter(entry,s,ram);
        if(vf3_c90f_adapter_contains(entry)) return vf3_c90f_adapter(entry,s,ram);
        if(vf3_c91_adapter_contains(entry)) return vf3_c91_adapter(entry,s,ram);
        if(vf3_c92_adapter_contains(entry)) return vf3_c92_adapter(entry,s,ram);
        if(vf3_c93_adapter_contains(entry)) return vf3_c93_adapter(entry,s,ram);
        if(vf3_c94_adapter_contains(entry)) return vf3_c94_adapter(entry,s,ram);
        if(vf3_advance_closure_adapter_contains(entry)) return vf3_advance_closure_adapter(entry,s,ram);
        if(vf3_advance_worker_adapter_contains(entry)) return vf3_advance_worker_adapter(entry,s,ram);
        if(vf3_advance_leaf_ranked_more_adapter_contains(entry)) return vf3_advance_leaf_ranked_more_adapter(entry,s,ram);
        if(vf3_advance_leaf_ranked_remainder_adapter_contains(entry)) return vf3_advance_leaf_ranked_remainder_adapter(entry,s,ram);
        if(vf3_advance_05b20e_adapter_contains(entry)) return vf3_advance_05b20e_adapter(entry,s,ram);
        if(vf3_tenpp_large_adapter_contains(entry)) return vf3_tenpp_large_adapter(entry,s,ram);
        if(vf3_tenpp_planned_adapter_contains(entry)) return vf3_tenpp_planned_adapter(entry,s,ram);
        if(vf3_tenpp_expanded_adapter_contains(entry)) return vf3_tenpp_expanded_adapter(entry,s,ram);
        if(vf3_tenpp_recovery_adapter_contains(entry)) return vf3_tenpp_recovery_adapter(entry,s,ram);
        if(vf3_tenpp_acceptance_adapter_contains(entry)) return vf3_tenpp_acceptance_adapter(entry,s,ram);
        if(vf3_tenpp_complex_adapter_contains(entry)) return vf3_tenpp_complex_adapter(entry,s,ram);
        if(vf3_tenpp_leaf_adapter_contains(entry)) return vf3_tenpp_leaf_adapter(entry,s,ram);
        if(vf3_phase2_adapter_contains(entry)) return vf3_phase2_adapter(entry,s,ram);
        if(vf3_phase1_adapter_contains(entry)) return vf3_phase1_adapter(entry,s,ram);
        if(vf3_sixth_loader_adapter_contains(entry)) return vf3_sixth_loader_adapter(entry,s,ram);
        if(vf3_seventh_adapter_contains(entry)) return vf3_seventh_adapter(entry,s,ram);
        if(vf3_seventh_c_adapter_contains(entry)) return vf3_seventh_c_adapter(entry,s,ram);
        if(vf3_seventh_c3_adapter_contains(entry)) return vf3_seventh_c3_adapter(entry,s,ram);
        if(vf3_seventh_c4_adapter_contains(entry)) return vf3_seventh_c4_adapter(entry,s,ram);
        if(vf3_seventh_c5_adapter_contains(entry)) return vf3_seventh_c5_adapter(entry,s,ram);
        if(vf3_seventh_c6_adapter_contains(entry)) return vf3_seventh_c6_adapter(entry,s,ram);
        if(vf3_seventh_c7_adapter_contains(entry)) return vf3_seventh_c7_adapter(entry,s,ram);
        if(vf3_seventh_c8_adapter_contains(entry)) return vf3_seventh_c8_adapter(entry,s,ram);
        if(vf3_seventh_c9_adapter_contains(entry)) return vf3_seventh_c9_adapter(entry,s,ram);
        if(vf3_seventh_c10_adapter_contains(entry)) return vf3_seventh_c10_adapter(entry,s,ram);
        if(vf3_seventh_c11_adapter_contains(entry)) return vf3_seventh_c11_adapter(entry,s,ram);
        if(vf3_seventh_c12_adapter_contains(entry)) return vf3_seventh_c12_adapter(entry,s,ram);
        if(vf3_seventh_c13_adapter_contains(entry)) return vf3_seventh_c13_adapter(entry,s,ram);
        if(vf3_seventh_c14_adapter_contains(entry)) return vf3_seventh_c14_adapter(entry,s,ram);
        if(vf3_eighth_adapter_contains(entry)) return vf3_eighth_adapter(entry,s,ram);
        if(vf3_fifth_leaf_adapter_contains(entry)) return vf3_fifth_leaf_adapter(entry,s,ram);
        if(vf3_fifth_adapter_contains(entry)) return vf3_fifth_adapter(entry,s,ram);
        if(vf3_device_adapter_contains(entry)) return vf3_device_adapter(entry,s,ram);
        if(vf3_next_adapter_contains(entry)) return vf3_next_adapter(entry,s,ram);
        if(vf3_motion_adapter_contains(entry)) return vf3_motion_adapter(entry,s,ram);
        if(vf3_fight_adapter_contains(entry)) return vf3_fight_adapter(entry,s,ram);
        if(vf3_motion_final_adapter_contains(entry)) return vf3_motion_final_adapter(entry,s,ram);
        if(vf3_fifth_leaf_unowned_adapter_contains(entry)) return vf3_fifth_leaf_unowned_adapter(entry,s,ram);
        if(vf3_motion_unowned_extra_adapter_contains(entry)) return vf3_motion_unowned_extra_adapter(entry,s,ram);
        if(vf3_fifth_leaf_extra_adapter_contains(entry)) return vf3_fifth_leaf_extra_adapter(entry,s,ram);
        if(vf3_ultimate_adapter_contains(entry)) return vf3_ultimate_adapter(entry,s,ram);
        if(vf3_tenpp_asset_adapter_contains(entry)) return vf3_tenpp_asset_adapter(entry,s,ram);
        if(vf3_tenpp_survey_adapter_contains(entry)) return vf3_tenpp_survey_adapter(entry,s,ram);
        if(vf3_sweep_adapter_contains(entry)) return vf3_sweep_adapter(entry,s,ram);
        if(vf3_aica_stub_adapter_contains(entry)) return vf3_aica_stub_adapter(entry,s,ram);
        if(vf3_tickgap_adapter_contains(entry)) return vf3_tickgap_adapter(entry,s,ram);
        /* The gap modules come last: they serve the bodies no earlier module
         * owns, and every PC an earlier module owns keeps its old owner. */
        if(vf3_gap_b01_adapter_contains(entry)) return vf3_gap_b01_adapter(entry,s,ram);
        if(vf3_gap_b02_adapter_contains(entry)) return vf3_gap_b02_adapter(entry,s,ram);
        if(vf3_gap_b03_adapter_contains(entry)) return vf3_gap_b03_adapter(entry,s,ram);
        if(vf3_gap_b04_adapter_contains(entry)) return vf3_gap_b04_adapter(entry,s,ram);
        if(vf3_gap_b05_adapter_contains(entry)) return vf3_gap_b05_adapter(entry,s,ram);
        if(vf3_gap_b06_adapter_contains(entry)) return vf3_gap_b06_adapter(entry,s,ram);
        if(vf3_gap_b07_adapter_contains(entry)) return vf3_gap_b07_adapter(entry,s,ram);
        if(vf3_boot_adapter_contains(entry)) return vf3_boot_adapter(entry,s,ram);        if(vf3_away_batch1_adapter_contains(entry)) return vf3_away_batch1_adapter(entry,s,ram);        if(vf3_away_batch1_adapter_contains(entry)) return vf3_away_batch1_adapter(entry,s,ram);        if(vf3_away_batch1_adapter_contains(entry)) return vf3_away_batch1_adapter(entry,s,ram);        if(vf3_away_batch1_adapter_contains(entry)) return vf3_away_batch1_adapter(entry,s,ram);        if(vf3_away_batch1_adapter_contains(entry)) return vf3_away_batch1_adapter(entry,s,ram);
        if(vf3_away_batch2_adapter_contains(entry)) return vf3_away_batch2_adapter(entry,s,ram);
        if(vf3_away_batch3_adapter_contains(entry)) return vf3_away_batch3_adapter(entry,s,ram);
        if(vf3_away_batch4_adapter_contains(entry)) return vf3_away_batch4_adapter(entry,s,ram);
        if(vf3_away_batch5_adapter_contains(entry)) return vf3_away_batch5_adapter(entry,s,ram);
        if(vf3_away_batch6_adapter_contains(entry)) return vf3_away_batch6_adapter(entry,s,ram);
        if(vf3_away_batch7_adapter_contains(entry)) return vf3_away_batch7_adapter(entry,s,ram);
        if(vf3_away_batch8_adapter_contains(entry)) return vf3_away_batch8_adapter(entry,s,ram);
        if(vf3_away_batch9_adapter_contains(entry)) return vf3_away_batch9_adapter(entry,s,ram);
        if(vf3_away_batch10_adapter_contains(entry)) return vf3_away_batch10_adapter(entry,s,ram);
        if(vf3_away_batch11_adapter_contains(entry)) return vf3_away_batch11_adapter(entry,s,ram);
        if(vf3_away_batch12_adapter_contains(entry)) return vf3_away_batch12_adapter(entry,s,ram);
        if(vf3_away_batch13_adapter_contains(entry)) return vf3_away_batch13_adapter(entry,s,ram);
        if(vf3_away_batch14_adapter_contains(entry)) return vf3_away_batch14_adapter(entry,s,ram);
        if(vf3_away_batch15_adapter_contains(entry)) return vf3_away_batch15_adapter(entry,s,ram);
        if(vf3_away_batch16_adapter_contains(entry)) return vf3_away_batch16_adapter(entry,s,ram);
        if(vf3_away_batch17_adapter_contains(entry)) return vf3_away_batch17_adapter(entry,s,ram);
        if(vf3_away_batch18_adapter_contains(entry)) return vf3_away_batch18_adapter(entry,s,ram);
        if(vf3_away_batch19_adapter_contains(entry)) return vf3_away_batch19_adapter(entry,s,ram);
        if(vf3_away_batch20_adapter_contains(entry)) return vf3_away_batch20_adapter(entry,s,ram);
        if(vf3_away_batch21_adapter_contains(entry)) return vf3_away_batch21_adapter(entry,s,ram);
        if(vf3_away_batch22_adapter_contains(entry)) return vf3_away_batch22_adapter(entry,s,ram);
        if(vf3_away_batch23_adapter_contains(entry)) return vf3_away_batch23_adapter(entry,s,ram);
        if(vf3_away_batch24_adapter_contains(entry)) return vf3_away_batch24_adapter(entry,s,ram);
        if(vf3_away_batch25_adapter_contains(entry)) return vf3_away_batch25_adapter(entry,s,ram);
        if(vf3_away_batch26_adapter_contains(entry)) return vf3_away_batch26_adapter(entry,s,ram);
        if(vf3_away_batch27_adapter_contains(entry)) return vf3_away_batch27_adapter(entry,s,ram);        if(vf3_away_batch27_adapter_contains(entry)) return vf3_away_batch27_adapter(entry,s,ram);
        if(vf3_away_batch28_adapter_contains(entry)) return vf3_away_batch28_adapter(entry,s,ram);
        if(vf3_away_batch29_adapter_contains(entry)) return vf3_away_batch29_adapter(entry,s,ram);
        if(vf3_away_batch30_adapter_contains(entry)) return vf3_away_batch30_adapter(entry,s,ram);
        if(vf3_away_batch31_adapter_contains(entry)) return vf3_away_batch31_adapter(entry,s,ram);
        if(vf3_away_batch32_adapter_contains(entry)) return vf3_away_batch32_adapter(entry,s,ram);
        if(vf3_away_batch33_adapter_contains(entry)) return vf3_away_batch33_adapter(entry,s,ram);
        if(vf3_away_batch34_adapter_contains(entry)) return vf3_away_batch34_adapter(entry,s,ram);
        if(vf3_away_batch35_adapter_contains(entry)) return vf3_away_batch35_adapter(entry,s,ram);
        if(vf3_away_batch36_adapter_contains(entry)) return vf3_away_batch36_adapter(entry,s,ram);
        if(vf3_away_batch37_adapter_contains(entry)) return vf3_away_batch37_adapter(entry,s,ram);
        if(vf3_away_batch38_adapter_contains(entry)) return vf3_away_batch38_adapter(entry,s,ram);
        if(vf3_away_batch39_adapter_contains(entry)) return vf3_away_batch39_adapter(entry,s,ram);
        if(vf3_away_batch40_adapter_contains(entry)) return vf3_away_batch40_adapter(entry,s,ram);
        if(vf3_away_batch41_adapter_contains(entry)) return vf3_away_batch41_adapter(entry,s,ram);
        if(vf3_away_batch42_adapter_contains(entry)) return vf3_away_batch42_adapter(entry,s,ram);
        if(vf3_away_batch43_adapter_contains(entry)) return vf3_away_batch43_adapter(entry,s,ram);
        if(vf3_away_batch44_adapter_contains(entry)) return vf3_away_batch44_adapter(entry,s,ram);
        if(vf3_away_batch45_adapter_contains(entry)) return vf3_away_batch45_adapter(entry,s,ram);
        if(vf3_away_batch46_adapter_contains(entry)) return vf3_away_batch46_adapter(entry,s,ram);
        if(vf3_away_batch47_adapter_contains(entry)) return vf3_away_batch47_adapter(entry,s,ram);
        if(vf3_away_batch48_adapter_contains(entry)) return vf3_away_batch48_adapter(entry,s,ram);
        if(vf3_away_batch49_adapter_contains(entry)) return vf3_away_batch49_adapter(entry,s,ram);
        if(vf3_away_batch50_adapter_contains(entry)) return vf3_away_batch50_adapter(entry,s,ram);
        if(vf3_away_batch51_adapter_contains(entry)) return vf3_away_batch51_adapter(entry,s,ram);
        if(vf3_away_batch52_adapter_contains(entry)) return vf3_away_batch52_adapter(entry,s,ram);
        if(vf3_away_batch53_adapter_contains(entry)) return vf3_away_batch53_adapter(entry,s,ram);
        if(vf3_away_batch54_adapter_contains(entry)) return vf3_away_batch54_adapter(entry,s,ram);
        if(vf3_away_batch55_adapter_contains(entry)) return vf3_away_batch55_adapter(entry,s,ram);
        if(vf3_away_batch56_adapter_contains(entry)) return vf3_away_batch56_adapter(entry,s,ram);
        if(vf3_away_batch57_adapter_contains(entry)) return vf3_away_batch57_adapter(entry,s,ram);
        if(vf3_away_batch58_adapter_contains(entry)) return vf3_away_batch58_adapter(entry,s,ram);
        if(vf3_away_batch59_adapter_contains(entry)) return vf3_away_batch59_adapter(entry,s,ram);
        if(vf3_away_batch60_adapter_contains(entry)) return vf3_away_batch60_adapter(entry,s,ram);
        if(vf3_away_batch61_adapter_contains(entry)) return vf3_away_batch61_adapter(entry,s,ram);
        if(vf3_away_batch62_adapter_contains(entry)) return vf3_away_batch62_adapter(entry,s,ram);
        if(vf3_away_batch63_adapter_contains(entry)) return vf3_away_batch63_adapter(entry,s,ram);
        if(vf3_away_batch64_adapter_contains(entry)) return vf3_away_batch64_adapter(entry,s,ram);
        if(vf3_away_batch65_adapter_contains(entry)) return vf3_away_batch65_adapter(entry,s,ram);
        if(vf3_away_batch66_adapter_contains(entry)) return vf3_away_batch66_adapter(entry,s,ram);
        if(vf3_away_batch67_adapter_contains(entry)) return vf3_away_batch67_adapter(entry,s,ram);
        if(vf3_away_batch68_adapter_contains(entry)) return vf3_away_batch68_adapter(entry,s,ram);
        if(vf3_away_batch69_adapter_contains(entry)) return vf3_away_batch69_adapter(entry,s,ram);
        if(vf3_away_batch70_adapter_contains(entry)) return vf3_away_batch70_adapter(entry,s,ram);
        if(vf3_away_batch71_adapter_contains(entry)) return vf3_away_batch71_adapter(entry,s,ram);
        if(vf3_away_batch72_adapter_contains(entry)) return vf3_away_batch72_adapter(entry,s,ram);
        if(vf3_away_batch73_adapter_contains(entry)) return vf3_away_batch73_adapter(entry,s,ram);
        if(vf3_away_batch74_adapter_contains(entry)) return vf3_away_batch74_adapter(entry,s,ram);
        if(vf3_away_batch75_adapter_contains(entry)) return vf3_away_batch75_adapter(entry,s,ram);
        if(vf3_away_batch76_adapter_contains(entry)) return vf3_away_batch76_adapter(entry,s,ram);
        if(vf3_away_batch77_adapter_contains(entry)) return vf3_away_batch77_adapter(entry,s,ram);
        if(vf3_away_batch78_adapter_contains(entry)) return vf3_away_batch78_adapter(entry,s,ram);
        if(vf3_away_batch79_adapter_contains(entry)) return vf3_away_batch79_adapter(entry,s,ram);
        if(vf3_away_batch80_adapter_contains(entry)) return vf3_away_batch80_adapter(entry,s,ram);
        if(vf3_away_batch81_adapter_contains(entry)) return vf3_away_batch81_adapter(entry,s,ram);
        if(vf3_away_batch82_adapter_contains(entry)) return vf3_away_batch82_adapter(entry,s,ram);
        if(vf3_away_batch83_adapter_contains(entry)) return vf3_away_batch83_adapter(entry,s,ram);
        if(vf3_away_batch84_adapter_contains(entry)) return vf3_away_batch84_adapter(entry,s,ram);
        if(vf3_away_batch85_adapter_contains(entry)) return vf3_away_batch85_adapter(entry,s,ram);
        if(vf3_away_batch86_adapter_contains(entry)) return vf3_away_batch86_adapter(entry,s,ram);
        if(vf3_away_batch87_adapter_contains(entry)) return vf3_away_batch87_adapter(entry,s,ram);
        if(vf3_away_batch88_adapter_contains(entry)) return vf3_away_batch88_adapter(entry,s,ram);
        if(vf3_away_batch89_adapter_contains(entry)) return vf3_away_batch89_adapter(entry,s,ram);
        if(vf3_away_batch90_adapter_contains(entry)) return vf3_away_batch90_adapter(entry,s,ram);
        if(vf3_away_batch91_adapter_contains(entry)) return vf3_away_batch91_adapter(entry,s,ram);
        if(vf3_away_batch92_adapter_contains(entry)) return vf3_away_batch92_adapter(entry,s,ram);
        if(vf3_away_batch93_adapter_contains(entry)) return vf3_away_batch93_adapter(entry,s,ram);
        if(vf3_away_batch94_adapter_contains(entry)) return vf3_away_batch94_adapter(entry,s,ram);
        if(vf3_away_batch95_adapter_contains(entry)) return vf3_away_batch95_adapter(entry,s,ram);
        if(vf3_away_batch96_adapter_contains(entry)) return vf3_away_batch96_adapter(entry,s,ram);
        if(vf3_away_batch97_adapter_contains(entry)) return vf3_away_batch97_adapter(entry,s,ram);
        if(vf3_away_batch98_adapter_contains(entry)) return vf3_away_batch98_adapter(entry,s,ram);
        if(vf3_away_batch99_adapter_contains(entry)) return vf3_away_batch99_adapter(entry,s,ram);
        if(vf3_away_batch100_adapter_contains(entry)) return vf3_away_batch100_adapter(entry,s,ram);
        if(vf3_away_batch101_adapter_contains(entry)) return vf3_away_batch101_adapter(entry,s,ram);
        if(vf3_away_batch102_adapter_contains(entry)) return vf3_away_batch102_adapter(entry,s,ram);
        if(vf3_away_batch103_adapter_contains(entry)) return vf3_away_batch103_adapter(entry,s,ram);
        if(vf3_away_batch104_adapter_contains(entry)) return vf3_away_batch104_adapter(entry,s,ram);
        if(vf3_away_batch105_adapter_contains(entry)) return vf3_away_batch105_adapter(entry,s,ram);
        if(vf3_away_batch106_adapter_contains(entry)) return vf3_away_batch106_adapter(entry,s,ram);
        if(vf3_away_batch107_adapter_contains(entry)) return vf3_away_batch107_adapter(entry,s,ram);
        if(vf3_away_batch108_adapter_contains(entry)) return vf3_away_batch108_adapter(entry,s,ram);
        if(vf3_away_batch109_adapter_contains(entry)) return vf3_away_batch109_adapter(entry,s,ram);
        if(vf3_away_batch110_adapter_contains(entry)) return vf3_away_batch110_adapter(entry,s,ram);
        if(vf3_away_batch111_adapter_contains(entry)) return vf3_away_batch111_adapter(entry,s,ram);
        if(vf3_away_batch112_adapter_contains(entry)) return vf3_away_batch112_adapter(entry,s,ram);
        if(vf3_away_batch113_adapter_contains(entry)) return vf3_away_batch113_adapter(entry,s,ram);
        if(vf3_away_batch114_adapter_contains(entry)) return vf3_away_batch114_adapter(entry,s,ram);
        if(vf3_away_batch115_adapter_contains(entry)) return vf3_away_batch115_adapter(entry,s,ram);
        if(vf3_away_batch116_adapter_contains(entry)) return vf3_away_batch116_adapter(entry,s,ram);
        if(vf3_away_batch117_adapter_contains(entry)) return vf3_away_batch117_adapter(entry,s,ram);
        if(vf3_away_batch118_adapter_contains(entry)) return vf3_away_batch118_adapter(entry,s,ram);
        if(vf3_away_batch119_adapter_contains(entry)) return vf3_away_batch119_adapter(entry,s,ram);
        if(vf3_away_batch120_adapter_contains(entry)) return vf3_away_batch120_adapter(entry,s,ram);
        if(vf3_away_batch121_adapter_contains(entry)) return vf3_away_batch121_adapter(entry,s,ram);
        if(vf3_away_batch122_adapter_contains(entry)) return vf3_away_batch122_adapter(entry,s,ram);
        if(vf3_away_batch123_adapter_contains(entry)) return vf3_away_batch123_adapter(entry,s,ram);
        if(vf3_away_batch124_adapter_contains(entry)) return vf3_away_batch124_adapter(entry,s,ram);
        if(vf3_away_batch125_adapter_contains(entry)) return vf3_away_batch125_adapter(entry,s,ram);
        if(vf3_away_batch126_adapter_contains(entry)) return vf3_away_batch126_adapter(entry,s,ram);
        if(vf3_away_batch127_adapter_contains(entry)) return vf3_away_batch127_adapter(entry,s,ram);
        if(vf3_away_batch128_adapter_contains(entry)) return vf3_away_batch128_adapter(entry,s,ram);
        if(vf3_away_batch129_adapter_contains(entry)) return vf3_away_batch129_adapter(entry,s,ram);
        if(vf3_away_batch130_adapter_contains(entry)) return vf3_away_batch130_adapter(entry,s,ram);
        if(vf3_away_batch131_adapter_contains(entry)) return vf3_away_batch131_adapter(entry,s,ram);
        if(vf3_away_batch132_adapter_contains(entry)) return vf3_away_batch132_adapter(entry,s,ram);
        if(vf3_away_batch133_adapter_contains(entry)) return vf3_away_batch133_adapter(entry,s,ram);
        if(vf3_away_batch134_adapter_contains(entry)) return vf3_away_batch134_adapter(entry,s,ram);
        if(vf3_away_batch135_adapter_contains(entry)) return vf3_away_batch135_adapter(entry,s,ram);
        if(vf3_away_batch136_adapter_contains(entry)) return vf3_away_batch136_adapter(entry,s,ram);
        if(vf3_away_batch137_adapter_contains(entry)) return vf3_away_batch137_adapter(entry,s,ram);
        if(vf3_away_batch138_adapter_contains(entry)) return vf3_away_batch138_adapter(entry,s,ram);
        if(vf3_away_batch139_adapter_contains(entry)) return vf3_away_batch139_adapter(entry,s,ram);
        if(vf3_away_batch140_adapter_contains(entry)) return vf3_away_batch140_adapter(entry,s,ram);
        if(vf3_away_batch141_adapter_contains(entry)) return vf3_away_batch141_adapter(entry,s,ram);
        if(vf3_away_batch142_adapter_contains(entry)) return vf3_away_batch142_adapter(entry,s,ram);
        if(vf3_away_batch143_adapter_contains(entry)) return vf3_away_batch143_adapter(entry,s,ram);
        if(vf3_away_batch144_adapter_contains(entry)) return vf3_away_batch144_adapter(entry,s,ram);
        if(vf3_away_batch145_adapter_contains(entry)) return vf3_away_batch145_adapter(entry,s,ram);
        if(vf3_away_batch146_adapter_contains(entry)) return vf3_away_batch146_adapter(entry,s,ram);
        if(vf3_away_batch147_adapter_contains(entry)) return vf3_away_batch147_adapter(entry,s,ram);
        if(vf3_away_batch148_adapter_contains(entry)) return vf3_away_batch148_adapter(entry,s,ram);
        if(vf3_away_batch149_adapter_contains(entry)) return vf3_away_batch149_adapter(entry,s,ram);
        if(vf3_away_batch150_adapter_contains(entry)) return vf3_away_batch150_adapter(entry,s,ram);
        if(vf3_away_batch151_adapter_contains(entry)) return vf3_away_batch151_adapter(entry,s,ram);
        if(vf3_away_batch152_adapter_contains(entry)) return vf3_away_batch152_adapter(entry,s,ram);
        if(vf3_away_batch153_adapter_contains(entry)) return vf3_away_batch153_adapter(entry,s,ram);
        if(vf3_away_batch154_adapter_contains(entry)) return vf3_away_batch154_adapter(entry,s,ram);
        if(vf3_away_batch155_adapter_contains(entry)) return vf3_away_batch155_adapter(entry,s,ram);
        if(vf3_away_batch156_adapter_contains(entry)) return vf3_away_batch156_adapter(entry,s,ram);
        if(vf3_away_batch157_adapter_contains(entry)) return vf3_away_batch157_adapter(entry,s,ram);
        if(vf3_away_batch158_adapter_contains(entry)) return vf3_away_batch158_adapter(entry,s,ram);
        if(vf3_away_batch159_adapter_contains(entry)) return vf3_away_batch159_adapter(entry,s,ram);
        if(vf3_away_batch160_adapter_contains(entry)) return vf3_away_batch160_adapter(entry,s,ram);
        if(vf3_away_batch161_adapter_contains(entry)) return vf3_away_batch161_adapter(entry,s,ram);
        if(vf3_away_batch162_adapter_contains(entry)) return vf3_away_batch162_adapter(entry,s,ram);
        if(vf3_away_batch163_adapter_contains(entry)) return vf3_away_batch163_adapter(entry,s,ram);
        if(vf3_away_batch164_adapter_contains(entry)) return vf3_away_batch164_adapter(entry,s,ram);
        if(vf3_away_batch165_adapter_contains(entry)) return vf3_away_batch165_adapter(entry,s,ram);
        if(vf3_away_batch166_adapter_contains(entry)) return vf3_away_batch166_adapter(entry,s,ram);
        if(vf3_away_batch167_adapter_contains(entry)) return vf3_away_batch167_adapter(entry,s,ram);
        if(vf3_away_batch168_adapter_contains(entry)) return vf3_away_batch168_adapter(entry,s,ram);
        if(vf3_away_batch169_adapter_contains(entry)) return vf3_away_batch169_adapter(entry,s,ram);
        if(vf3_away_batch170_adapter_contains(entry)) return vf3_away_batch170_adapter(entry,s,ram);
        if(vf3_away_batch171_adapter_contains(entry)) return vf3_away_batch171_adapter(entry,s,ram);
        if(vf3_away_batch172_adapter_contains(entry)) return vf3_away_batch172_adapter(entry,s,ram);
        if(vf3_away_batch173_adapter_contains(entry)) return vf3_away_batch173_adapter(entry,s,ram);
        if(vf3_away_batch174_adapter_contains(entry)) return vf3_away_batch174_adapter(entry,s,ram);
        if(vf3_away_batch175_adapter_contains(entry)) return vf3_away_batch175_adapter(entry,s,ram);
        if(vf3_away_batch176_adapter_contains(entry)) return vf3_away_batch176_adapter(entry,s,ram);
        if(vf3_away_batch177_adapter_contains(entry)) return vf3_away_batch177_adapter(entry,s,ram);
        if(vf3_away_batch178_adapter_contains(entry)) return vf3_away_batch178_adapter(entry,s,ram);
        if(vf3_away_batch179_adapter_contains(entry)) return vf3_away_batch179_adapter(entry,s,ram);
        if(vf3_away_batch180_adapter_contains(entry)) return vf3_away_batch180_adapter(entry,s,ram);
        if(vf3_away_batch181_adapter_contains(entry)) return vf3_away_batch181_adapter(entry,s,ram);
        if(vf3_away_batch182_adapter_contains(entry)) return vf3_away_batch182_adapter(entry,s,ram);
        if(vf3_away_batch183_adapter_contains(entry)) return vf3_away_batch183_adapter(entry,s,ram);
        if(vf3_away_batch184_adapter_contains(entry)) return vf3_away_batch184_adapter(entry,s,ram);
        if(vf3_away_batch185_adapter_contains(entry)) return vf3_away_batch185_adapter(entry,s,ram);
        if(vf3_away_batch186_adapter_contains(entry)) return vf3_away_batch186_adapter(entry,s,ram);
        if(vf3_away_batch187_adapter_contains(entry)) return vf3_away_batch187_adapter(entry,s,ram);
        if(vf3_away_batch188_adapter_contains(entry)) return vf3_away_batch188_adapter(entry,s,ram);
        if(vf3_away_batch189_adapter_contains(entry)) return vf3_away_batch189_adapter(entry,s,ram);
        if(vf3_away_batch190_adapter_contains(entry)) return vf3_away_batch190_adapter(entry,s,ram);
        if(vf3_away_batch191_adapter_contains(entry)) return vf3_away_batch191_adapter(entry,s,ram);
        if(vf3_away_batch192_adapter_contains(entry)) return vf3_away_batch192_adapter(entry,s,ram);
        if(vf3_away_batch193_adapter_contains(entry)) return vf3_away_batch193_adapter(entry,s,ram);
        if(vf3_away_batch194_adapter_contains(entry)) return vf3_away_batch194_adapter(entry,s,ram);
        if(vf3_away_batch195_adapter_contains(entry)) return vf3_away_batch195_adapter(entry,s,ram);
        if(vf3_away_batch196_adapter_contains(entry)) return vf3_away_batch196_adapter(entry,s,ram);
        if(vf3_away_batch197_adapter_contains(entry)) return vf3_away_batch197_adapter(entry,s,ram);
        if(vf3_away_batch198_adapter_contains(entry)) return vf3_away_batch198_adapter(entry,s,ram);
        if(vf3_away_batch199_adapter_contains(entry)) return vf3_away_batch199_adapter(entry,s,ram);
        if(vf3_away_batch200_adapter_contains(entry)) return vf3_away_batch200_adapter(entry,s,ram);
        if(vf3_away_batch201_adapter_contains(entry)) return vf3_away_batch201_adapter(entry,s,ram);
        if(vf3_away_batch202_adapter_contains(entry)) return vf3_away_batch202_adapter(entry,s,ram);
        if(vf3_away_batch203_adapter_contains(entry)) return vf3_away_batch203_adapter(entry,s,ram);
        if(vf3_away_batch204_adapter_contains(entry)) return vf3_away_batch204_adapter(entry,s,ram);
        if(vf3_away_batch205_adapter_contains(entry)) return vf3_away_batch205_adapter(entry,s,ram);
        if(vf3_away_batch206_adapter_contains(entry)) return vf3_away_batch206_adapter(entry,s,ram);
        if(vf3_away_batch207_adapter_contains(entry)) return vf3_away_batch207_adapter(entry,s,ram);
        if(vf3_away_batch208_adapter_contains(entry)) return vf3_away_batch208_adapter(entry,s,ram);
        if(vf3_away_batch209_adapter_contains(entry)) return vf3_away_batch209_adapter(entry,s,ram);
        if(vf3_away_batch210_adapter_contains(entry)) return vf3_away_batch210_adapter(entry,s,ram);
        if(vf3_away_batch211_adapter_contains(entry)) return vf3_away_batch211_adapter(entry,s,ram);
        if(vf3_away_batch212_adapter_contains(entry)) return vf3_away_batch212_adapter(entry,s,ram);
        if(vf3_away_batch213_adapter_contains(entry)) return vf3_away_batch213_adapter(entry,s,ram);
        if(vf3_away_batch214_adapter_contains(entry)) return vf3_away_batch214_adapter(entry,s,ram);
        if(vf3_away_batch215_adapter_contains(entry)) return vf3_away_batch215_adapter(entry,s,ram);
        if(vf3_away_batch216_adapter_contains(entry)) return vf3_away_batch216_adapter(entry,s,ram);
        if(vf3_away_batch217_adapter_contains(entry)) return vf3_away_batch217_adapter(entry,s,ram);
        if(vf3_away_batch218_adapter_contains(entry)) return vf3_away_batch218_adapter(entry,s,ram);
        if(vf3_away_batch219_adapter_contains(entry)) return vf3_away_batch219_adapter(entry,s,ram);
        if(vf3_away_batch220_adapter_contains(entry)) return vf3_away_batch220_adapter(entry,s,ram);
        if(vf3_away_batch221_adapter_contains(entry)) return vf3_away_batch221_adapter(entry,s,ram);
        if(vf3_away_batch222_adapter_contains(entry)) return vf3_away_batch222_adapter(entry,s,ram);
        if(vf3_away_batch223_adapter_contains(entry)) return vf3_away_batch223_adapter(entry,s,ram);
        if(vf3_away_batch224_adapter_contains(entry)) return vf3_away_batch224_adapter(entry,s,ram);
        if(vf3_away_batch225_adapter_contains(entry)) return vf3_away_batch225_adapter(entry,s,ram);
        if(vf3_away_batch226_adapter_contains(entry)) return vf3_away_batch226_adapter(entry,s,ram);
        if(vf3_away_batch227_adapter_contains(entry)) return vf3_away_batch227_adapter(entry,s,ram);
        if(vf3_away_batch228_adapter_contains(entry)) return vf3_away_batch228_adapter(entry,s,ram);
        if(vf3_away_batch229_adapter_contains(entry)) return vf3_away_batch229_adapter(entry,s,ram);
        if(vf3_away_batch230_adapter_contains(entry)) return vf3_away_batch230_adapter(entry,s,ram);
        if(vf3_away_batch231_adapter_contains(entry)) return vf3_away_batch231_adapter(entry,s,ram);
        if(vf3_away_batch232_adapter_contains(entry)) return vf3_away_batch232_adapter(entry,s,ram);
        if(vf3_away_batch233_adapter_contains(entry)) return vf3_away_batch233_adapter(entry,s,ram);
        if(vf3_away_batch234_adapter_contains(entry)) return vf3_away_batch234_adapter(entry,s,ram);
        if(vf3_away_batch235_adapter_contains(entry)) return vf3_away_batch235_adapter(entry,s,ram);
        if(vf3_away_batch236_adapter_contains(entry)) return vf3_away_batch236_adapter(entry,s,ram);
        if(vf3_away_batch237_adapter_contains(entry)) return vf3_away_batch237_adapter(entry,s,ram);
        if(vf3_away_batch238_adapter_contains(entry)) return vf3_away_batch238_adapter(entry,s,ram);
        if(vf3_away_batch239_adapter_contains(entry)) return vf3_away_batch239_adapter(entry,s,ram);
        if(vf3_away_batch240_adapter_contains(entry)) return vf3_away_batch240_adapter(entry,s,ram);
        if(vf3_away_batch241_adapter_contains(entry)) return vf3_away_batch241_adapter(entry,s,ram);
        if(vf3_away_batch242_adapter_contains(entry)) return vf3_away_batch242_adapter(entry,s,ram);
        if(vf3_away_batch243_adapter_contains(entry)) return vf3_away_batch243_adapter(entry,s,ram);
        if(vf3_away_batch244_adapter_contains(entry)) return vf3_away_batch244_adapter(entry,s,ram);
        if(vf3_away_batch245_adapter_contains(entry)) return vf3_away_batch245_adapter(entry,s,ram);
        if(vf3_away_batch246_adapter_contains(entry)) return vf3_away_batch246_adapter(entry,s,ram);
        if(vf3_away_batch247_adapter_contains(entry)) return vf3_away_batch247_adapter(entry,s,ram);
        if(vf3_away_batch248_adapter_contains(entry)) return vf3_away_batch248_adapter(entry,s,ram);
        if(vf3_away_batch249_adapter_contains(entry)) return vf3_away_batch249_adapter(entry,s,ram);
        if(vf3_away_batch250_adapter_contains(entry)) return vf3_away_batch250_adapter(entry,s,ram);
        if(vf3_away_batch251_adapter_contains(entry)) return vf3_away_batch251_adapter(entry,s,ram);
        if(vf3_away_batch252_adapter_contains(entry)) return vf3_away_batch252_adapter(entry,s,ram);
        if(vf3_away_batch253_adapter_contains(entry)) return vf3_away_batch253_adapter(entry,s,ram);
        if(vf3_away_batch254_adapter_contains(entry)) return vf3_away_batch254_adapter(entry,s,ram);
        if(vf3_away_batch255_adapter_contains(entry)) return vf3_away_batch255_adapter(entry,s,ram);
        if(vf3_away_batch256_adapter_contains(entry)) return vf3_away_batch256_adapter(entry,s,ram);
        if(vf3_away_batch257_adapter_contains(entry)) return vf3_away_batch257_adapter(entry,s,ram);
        if(vf3_away_batch258_adapter_contains(entry)) return vf3_away_batch258_adapter(entry,s,ram);
        if(vf3_away_batch259_adapter_contains(entry)) return vf3_away_batch259_adapter(entry,s,ram);
        if(vf3_away_batch260_adapter_contains(entry)) return vf3_away_batch260_adapter(entry,s,ram);
        if(vf3_away_batch261_adapter_contains(entry)) return vf3_away_batch261_adapter(entry,s,ram);
        if(vf3_away_batch262_adapter_contains(entry)) return vf3_away_batch262_adapter(entry,s,ram);






        if(vf3_boot_rte_adapter_contains(entry)) return vf3_boot_rte_adapter(entry,s,ram);
        /* The off-inventory entry 0x8C0AE97E: the boot reaches it through a
         * function pointer, so the inventory's call graph never saw it and no
         * other module claims it. */
        if(vf3_offinv_adapter_contains(entry)) return vf3_offinv_adapter(entry,s,ram);
        if(vf3_offinv_b02_adapter_contains(entry)) return vf3_offinv_b02_adapter(entry,s,ram);
        if(vf3_offinv_b03_adapter_contains(entry)) return vf3_offinv_b03_adapter(entry,s,ram);
        if(vf3_offinv_b04_adapter_contains(entry)) return vf3_offinv_b04_adapter(entry,s,ram);
        extern int vf3_display_clip_recovery_contains(uint32_t);
        extern int vf3_display_clip_recovery(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
        extern int vf3_display_light_recovery_contains(uint32_t);
        extern int vf3_display_light_recovery(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
        extern int vf3_camera_dispatch_recovery_contains(uint32_t);
        extern int vf3_camera_dispatch_recovery(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
        if(vf3_display_clip_recovery_contains(entry)) return vf3_display_clip_recovery(entry,s,ram);
        if(vf3_display_light_recovery_contains(entry)) return vf3_display_light_recovery(entry,s,ram);
        if(vf3_camera_dispatch_recovery_contains(entry)) return vf3_camera_dispatch_recovery(entry,s,ram);
        return vf3_matrix_adapter(entry,s,ram);
    }
    s->pc=R(16);
    return ram->oob==0;
}

/* Dispatcher entry. The two verification hooks wrap the generated chain so a
 * readable port can pre-empt any ported entry, and an entry no ported code
 * owns (the chain fails at that very address) can be answered by a recorded
 * oracle effect. Both hooks are NULL outside tests. */
static int vf3_matrix_family_dispatch(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
    int ok, handled=0;
    /* The run's time is over (the budget hook has no more events to give): the
     * chain stopped at the address the budget ran out at, not at an address it
     * could not serve.  The missing hook is for the second case only: sending
     * the first one there makes the host report a missing port for a guest
     * that simply ran out of frames. */
    int out_of_time = 0;
    if(vf3_family_override) {
        ok=vf3_family_override(entry&0x1FFFFFFFu,s,ram,&handled);
        if(handled) return ok;
    }
    ok=vf3_matrix_family_core(entry,s,ram);
    /* A module that failed without naming the address it stopped at leaves
     * failed_pc empty; record the entry the chain could not serve so the
     * harness can name it instead of printing a bare zero. */
    if(!ok && !s->failed_pc && !s->lost_pc) s->lost_pc=entry;
    /* A module that reaches a register-indirect jump whose target it was not generated with stops at that target with the jump
     * already taken (delay slot done, pr kept). The target is owned by another module or by nobody: continue there as the tail
     * transfer it is. An exhausted step budget (counter wrapped) is not such a stop and is left to the caller. */
    while(!ok && s->failed_pc) {
        if(s->budget==0xFFFFFFFFu) {   /* the step budget ran out: the hook lets time pass (interrupts) and refills it, in place */
            const uint32_t more=vf3_family_budget_hook?vf3_family_budget_hook(s):0;
            if(!more) { out_of_time = 1; break; }
            s->budget=more;
        } else if(!vf3_family_tail_retry || (s->failed_pc&0x1FFFFFFFu)==(entry&0x1FFFFFFFu)) break;
        const uint32_t target=s->failed_pc;
        s->failed_pc=0;
        entry=target;
        /* A tail transfer resumes at a PC the caller never entered through a
         * jsr, so the entry hook above never sees it.  The hook here names
         * the address the dispatcher resumed at - the only way to tell which
         * code the guest actually ran. */
        if(vf3_family_tail_enter) vf3_family_tail_enter(target&0x1FFFFFFFu,s,ram,0);
        ok=vf3_matrix_family_core(entry,s,ram);
    }
    if(!ok && !out_of_time && vf3_family_missing && s->failed_pc==(entry&0x1FFFFFFFu)) {
        ok=vf3_family_missing(entry&0x1FFFFFFFu,s,ram,&handled);
        if(handled) return ok;
        ok=0;
    }
    if(!ok && vf3_family_fail) vf3_family_fail(entry&0x1FFFFFFFu,s,ram,&handled);
    return ok;
}
static int vf3_matrix_family_once(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
    int ok;
    if(vf3_family_enter) vf3_family_enter(entry&0x1FFFFFFFu,s,ram,0);
    ok=vf3_matrix_family_dispatch(entry,s,ram);
    if(vf3_family_leave) vf3_family_leave(entry&0x1FFFFFFFu,s,ram,ok);
    return ok;
}
/* A call is finished when control is back at the address the caller put in pr.
 * The generated chain may hand back an earlier pc (a callee that tail-jumped
 * into a fragment, or whose own continuation lives in another adapter); with
 * vf3_family_complete_calls set, the continuation is run here, as a nested
 * dispatch, so its rts is consumed by this call and not by the caller adapter
 * that would otherwise execute the callee's tail inline and then return with
 * the caller's own resume address still pending. */
/* The budget hook: the guest's step budget ran out.  It gets the machine
 * state, because the events it dispatches (the interrupt handlers) have to
 * run with the registers the guest had at that point. */
uint32_t (*vf3_family_budget_hook)(vf3_matrix_state *s);
int vf3_family_tail_retry;      /* continue at the target of an indirect jump a module was not generated with */
uint32_t vf3_family_extra_stop;   /* a second address that ends a completion loop (0: none) */
int vf3_family_complete_calls;
int (*vf3_family_call_entry)(uint32_t entry);
int vf3_matrix_family(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
    uint32_t want=s->v[16]&0x1FFFFFFFu;
    int ok=vf3_matrix_family_once(entry,s,ram);
    /* only a real call target owns its pr: a fragment seed entered in the middle of a function sees a
     * stale pr left by an inner call, and must hand its continuation back to the adapter that forwarded it */
    int complete=vf3_family_complete_calls && (!vf3_family_call_entry || vf3_family_call_entry(entry&0x1FFFFFFFu));
    while(complete && ok && (s->pc&0x1FFFFFFFu)!=want && (!vf3_family_extra_stop || (s->pc&0x1FFFFFFFu)!=(vf3_family_extra_stop&0x1FFFFFFFu))) {
        uint32_t next=s->pc;
        if((next&0x1FFFFFFFu)==(entry&0x1FFFFFFFu) && next==entry) break;
        ok=vf3_matrix_family_once(next,s,ram);
        if(ok && s->pc==next) break;
        entry=next;
    }
    return ok;
}
int vf3_matrix_family_readable(uint32_t entry,vf3_matrix_state*s,const vf3_ram_map*ram) {
    if(!vf3_fpu_supported(FPSCR)) return 0;
    return vf3_matrix_family_core(entry,s,ram);
}
