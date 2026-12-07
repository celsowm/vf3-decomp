#ifndef VF3_MATRIX_FAMILY_H
#define VF3_MATRIX_FAMILY_H
#include "fight/poly_classify.h"
struct vf3_task_driver_scope;
typedef struct { uint32_t v[54]; uint32_t pc, failed_pc, gbr, bank[8]; unsigned budget, gbr_known, bank_known;
    /* Native continuation owner, never part of the captured guest state. */
    struct vf3_task_driver_scope *task_driver;
    /* Entry the dispatcher could not route, when the failing module left
     * failed_pc empty.  Diagnostic only, never part of the guest state. */
    uint32_t lost_pc;
    /* REIOS GD-ROM drive state carried by the corpus for this case.  The drive
     * is not SH-4 RAM: its request counter and its status live in the BIOS
     * service, survive across calls and decide whether GDROM_REQ_CMD is
     * accepted at all.  gd_state holds the sixteen words the observer logged
     * (last_request_id, next_request_id, status, command, params[4], result[4],
     * cur_sector, multi_read_sector, multi_read_offset, multi_read_count); the
     * replay seeds it before the case and the service model runs forward from
     * there.  gd_state_known is 0 when the corpus carries no drive state, and
     * the service then keeps its narrow idle behaviour. */
    uint32_t gd_state[16];
    unsigned gd_state_known;
} vf3_matrix_state;
/* Complete helper semantics, with guest state isolated in this adapter.
 * State layout is the existing 37 words, XF[16], then FPUL. */
int vf3_matrix_family(uint32_t entry,vf3_matrix_state *state,const vf3_ram_map *ram);
/* The SH-4 mirrors the 0x0c000000 region at 0x8c000000 and 0xac000000, and the
 * same code legitimately runs under all three.  A branch into the 0xac mirror
 * makes the code there compute 0xac-prefixed PC-relative addresses, so the
 * caller has to tell the callee which mirror it jumped to: the router masks
 * the entry PC to 29 bits, which loses that alias.  The caller sets these
 * two words right before it hands control over; the callee reads them once,
 * on entry, and derives its code base from them. */
extern uint32_t vf3_matrix_call_alias;    /* top byte of the call target */
extern uint32_t vf3_matrix_call_alias_pc;  /* masked PC of that target (0xffffffff: none) */
/* The store queue's flush into the Tile Accelerator: the display commands.
 * The SH-4's store queue is 32 bytes; a PREF into the queue area sends them to
 * the address the queue's area register selects, and only the flushes that
 * land below 8 MB are polygon commands (the rest go to the YUV converter and
 * to the VRAM).  The native tick sets this hook to collect them; when it is
 * NULL the flushes are dropped. */
extern void (*vf3_ta_flush_hook)(const uint32_t *words, unsigned n);
/* A word written into the PVR2's VRAM; the address is the physical one the
 * writer used (0x10800000 and up: the 64 bit view, 0x04000000: the 32 bit view). */
extern void (*vf3_vram_hook)(uint32_t dest, uint32_t value);
/* A write into the PVR2's register file (0x005F8000..0x005F9FFF). */
extern void (*vf3_pvr_reg_hook)(uint32_t addr, uint32_t value);
/* Shared ABI mechanics for statically translated callers. */
uint32_t vf3_matrix_read(const vf3_ram_map*,uint32_t,unsigned);
void vf3_matrix_write(const vf3_ram_map*,uint32_t,uint32_t,unsigned);
void vf3_matrix_load(vf3_matrix_state*,const vf3_ram_map*,unsigned,uint32_t);
void vf3_matrix_store(vf3_matrix_state*,const vf3_ram_map*,unsigned,uint32_t);
void vf3_matrix_move(vf3_matrix_state*,unsigned,unsigned);
void vf3_matrix_swap(vf3_matrix_state*);
/* SH-4 LDC to SR. A bank transition requires both register banks.  The
 * `_at` form carries the PC the guest continues at, because the reference
 * reevaluates interrupts after the write (UpdateSR): the host's poll hook
 * (sys/sh4_irq.h) can deliver a pending entry before the continuation runs.
 * A zero resume_pc means the caller has no boundary to advertise. */
int vf3_sh4_ldc_sr(vf3_matrix_state *s, uint32_t value);
int vf3_sh4_ldc_sr_at(vf3_matrix_state *s, uint32_t value, uint32_t resume_pc);
/* The memory form (`ldc.l @Rn+,SR`); its continuation is the next PC, because
 * the instruction has no delay slot. */
int vf3_sh4_ldcl_sr(vf3_matrix_state *s, const vf3_ram_map *ram, unsigned reg);
int vf3_sh4_ldcl_sr_at(vf3_matrix_state *s, const vf3_ram_map *ram, unsigned reg,
                       uint32_t resume_pc);
int vf3_matrix_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_fight_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_fight_adapter_contains(uint32_t);
int vf3_motion_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_adapter_contains(uint32_t);
int vf3_next_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_next_adapter_contains(uint32_t);
int vf3_fifth_leaf_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_fifth_leaf_adapter_contains(uint32_t);
int vf3_fifth_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_fifth_adapter_contains(uint32_t);
int vf3_sixth_loader_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_sixth_loader_adapter_contains(uint32_t);
int vf3_seventh_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_adapter_contains(uint32_t);
int vf3_seventh_c_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c_adapter_contains(uint32_t);
int vf3_seventh_c3_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c3_adapter_contains(uint32_t);
int vf3_seventh_c4_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c4_adapter_contains(uint32_t);
int vf3_seventh_c5_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c5_adapter_contains(uint32_t);
int vf3_seventh_c6_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c6_adapter_contains(uint32_t);
int vf3_seventh_c7_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c7_adapter_contains(uint32_t);
int vf3_seventh_c8_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c8_adapter_contains(uint32_t);
int vf3_seventh_c9_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c9_adapter_contains(uint32_t);
int vf3_seventh_c10_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c10_adapter_contains(uint32_t);
int vf3_seventh_c11_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c11_adapter_contains(uint32_t);
int vf3_seventh_c12_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c12_adapter_contains(uint32_t);
int vf3_seventh_c13_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c13_adapter_contains(uint32_t);
int vf3_seventh_c14_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_seventh_c14_adapter_contains(uint32_t);
int vf3_eighth_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_eighth_adapter_contains(uint32_t);
int vf3_phase1_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_phase1_adapter_contains(uint32_t);
int vf3_phase2_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_phase2_adapter_contains(uint32_t);
int vf3_device_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_device_adapter_contains(uint32_t);
int vf3_motion_final_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_final_adapter_contains(uint32_t);
int vf3_fifth_leaf_unowned_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_fifth_leaf_unowned_adapter_contains(uint32_t);
int vf3_motion_unowned_extra_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_motion_unowned_extra_adapter_contains(uint32_t);
int vf3_fifth_leaf_extra_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_fifth_leaf_extra_adapter_contains(uint32_t);
int vf3_ultimate_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_ultimate_adapter_contains(uint32_t);
int vf3_tickgap_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tickgap_adapter_contains(uint32_t);
int vf3_tenpp_asset_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_tenpp_asset_adapter_contains(uint32_t);
int vf3_aica_stub_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_aica_stub_adapter_contains(uint32_t);
int vf3_sweep_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_sweep_adapter_contains(uint32_t);
int vf3_9970a_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_9970a_adapter_contains(uint32_t);
int vf3_09b_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_09b_adapter_contains(uint32_t);
int vf3_0a67_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_0a67_adapter_contains(uint32_t);
int vf3_03ae_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_03ae_adapter_contains(uint32_t);
int vf3_0c4d_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_0c4d_adapter_contains(uint32_t);
int vf3_0898_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_0898_adapter_contains(uint32_t);
int vf3_c80_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c80_adapter_contains(uint32_t);
int vf3_c81_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c81_adapter_contains(uint32_t);
int vf3_c82_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c82_adapter_contains(uint32_t);
int vf3_c90_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c90_adapter_contains(uint32_t);
int vf3_c90b_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c90b_adapter_contains(uint32_t);
int vf3_c90d_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c90d_adapter_contains(uint32_t);
int vf3_camera_mode23_recovery(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_camera_mode23_recovery_contains(uint32_t);
int vf3_c90e_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c90e_adapter_contains(uint32_t);
int vf3_c90f_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c90f_adapter_contains(uint32_t);
int vf3_c91_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c91_adapter_contains(uint32_t);
int vf3_c92_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c92_adapter_contains(uint32_t);
int vf3_c93_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c93_adapter_contains(uint32_t);
int vf3_c94_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c94_adapter_contains(uint32_t);
int vf3_c95_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c95_adapter_contains(uint32_t);
int vf3_c96_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c96_adapter_contains(uint32_t);
int vf3_c97_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c97_adapter_contains(uint32_t);
int vf3_c98_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c98_adapter_contains(uint32_t);
int vf3_c99_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c99_adapter_contains(uint32_t);
int vf3_c101_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c101_adapter_contains(uint32_t);
int vf3_c102_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c102_adapter_contains(uint32_t);
int vf3_c103_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c103_adapter_contains(uint32_t);
int vf3_c105_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_c105_adapter_contains(uint32_t);
int vf3_gap_b01_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_gap_b01_adapter_contains(uint32_t);
int vf3_gap_b02_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_gap_b02_adapter_contains(uint32_t);
int vf3_gap_b03_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_gap_b03_adapter_contains(uint32_t);
int vf3_gap_b04_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_gap_b04_adapter_contains(uint32_t);
int vf3_gap_b05_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_gap_b05_adapter_contains(uint32_t);
int vf3_gap_b06_adapter(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
int vf3_gap_b06_adapter_contains(uint32_t);
int vf3_motion_record_init(vf3_matrix_state*,const vf3_ram_map*);
int vf3_fight_angle(vf3_matrix_state*,const vf3_ram_map*);
int vf3_fight_mesh(uint32_t,vf3_matrix_state*,const vf3_ram_map*);
#endif
