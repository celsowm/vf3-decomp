/* Shared state of the native tick: the machine around the run, the
 * AICA's registers and sound RAM, and the tracing hooks.  The tick and
 * its device bus are native_tick.c; the sound chip is native_aica.c; the
 * entry tracer is native_tick_trace.c. */
#ifndef VF3_FIGHT_NATIVE_TICK_INTERNAL_H
#define VF3_FIGHT_NATIVE_TICK_INTERNAL_H

#include "fight/native_tick.h"
#include "fight/family_hooks.h"
#include "fight/matrix_family.h"
#include "sys/aica_arm.h"
#include "sys/aica_mixer.h"
#include "sys/aica_model.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AICA_RAM_BASE 0x00800000u
#define AICA_RAM_LEN 0x200000u
/* The ARM7 sound driver answers the SH-4 upload mailbox at 0x008000B0 (command, written by the SH-4) / 0x008000B4 (state,
 * written by the driver): the driver raises B4 once it is idle, the SH-4 sets B0 = 1, the driver clears B4 when it has taken
 * the data, the SH-4 clears B0. Poll counts measured in the emulator from savestate 21 (docs/re/phase4_findings.md). */
#define AICA_MBOX_CMD 0x008000B0u
#define AICA_MBOX_STATE 0x008000B4u
#define AICA_MBOX_IDLE_POLLS 2223u
#define AICA_MBOX_BUSY_POLLS 5947u
/* The upload engine: the SH-4 writes source / destination / length to 0x90 / 0x94 / 0x98 and polls 0x98, which reads back the
 * length until the driver has copied it. Emulator state 27: 325,867 and 315,413 busy reads for two 0x25EB0-byte uploads,
 * about 2.1 reads per byte. */
#define AICA_UPLOAD_LEN 0x00800098u
#define AICA_UPLOAD_POLLS_PER_BYTE_X10 21u
#define AICA_REG_ARMRST 0x00702C00u

/* The machine around one tick run (see native_tick.c).  A nested run (an
 * interrupt handler) saves and restores it. */
typedef struct vf3_native_machine {
    unsigned reads, writes, readable_calls, native_display_calls, unowned_calls;
    uint32_t first_unowned;
    uint32_t *ta;
    size_t ta_len, ta_cap;
    uint8_t *ram;                /* the image of the run in progress */
    unsigned budget;             /* guest-step budget of a run (0: the default, effectively unlimited) */
    uint32_t extra_stop;         /* a second address that ends the run (0: none) */
    uint32_t stop_pc;            /* run ends when control reaches this address (0: the return sentinel) */
    uint32_t generated_root;     /* differential-test override for one root entry */
    uint32_t readable_root;      /* route one root through the readable family router */
    vf3_gdrom *gd;               /* optional GD-ROM model behind the BIOS vector */
    unsigned bios_calls;
    vf3_asic_irq asic_irq;
    unsigned render_started;     /* STARTRENDER writes not yet taken by the caller */
    unsigned render_starts_total; /* every STARTRENDER write of the run */
    uint32_t maple_list;         /* SB_MDSTAR as last written */
    unsigned maple_started;      /* Maple DMA starts (SB_MDST written with bit 0) not yet taken by the caller */
    /* SB_MDST (0x005F6C18): the Maple-DMA start.  The guest polls it before and
     * after every transfer to know whether the answer is already in its memory
     * (Flycast's maple_SB_MDST_Write runs the transfer there and clears the
     * register when the answer has been written).  The port answered the list
     * at the next vblank instead, so the guest read a buffer the model had not
     * written yet. */
    uint32_t maple_mdst;
    uint16_t maple_buttons;      /* the stand-in pad's buttons (the host's) */
    /* The pad's analog axes: the guest reads them in the same Maple reply as
     * the buttons (the GET_CONDITION answer carries both). */
    uint8_t maple_rtrig, maple_ltrig, maple_joyx, maple_joyy, maple_joy2x, maple_joy2y;
    unsigned dma2_started;       /* SH-4 DMAC channel 2 starts (CHCR2 written with DE) not yet taken by the caller */
    /* The SH-4's DMA channel 2 and the SB's channel 2 registers: the game
     * copies a block of main RAM into the PVR2's Tile Accelerator area with
     * them (the display commands that do not go through the store queue). */
    uint32_t dmac_sar2, dmac_dar2, dmac_dmatcr2, dmac_chcr2;
    uint32_t sb_c2dstat, sb_c2dlen;
    /* The system bus' long mode bits (SB_LMMODE0/1): they pick the 32 bit or
     * the 64 bit path of the PVR2's texture memory window at 0x11000000. */
    uint32_t sb_lmmode0, sb_lmmode1;
    /* The GD-ROM's registers: the status register (the drive is idle and
     * ready) and the unit status (the disc is in the drive). */
    uint32_t gd_status, gd_unit_status;
    /* the state of the run in progress: the device log wants the caller's PC */
    vf3_matrix_state *cur;
    /* the readable port that is running right now (0: none): a readable port
     * does not write the guest PC while it runs, so the watchdog needs its
     * own field to name the port the guest is stuck in. */
    uint32_t readable_entry;
} vf3_native_machine;

extern vf3_native_machine machine;

/* the AICA's own state (native_aica.c) */
extern uint8_t aica_ram[AICA_RAM_LEN];
extern vf3_aica_model aica_model;
extern vf3_aica_arm aica_arm;
extern int aica_up;
extern uint32_t aica_cmd_hist[256];
extern uint64_t aica_ram_hi_writes, aica_ram_hi_bytes;
extern unsigned aica_mbox_polls;
extern uint32_t aica_upload_len;
extern uint64_t aica_upload_polls_left;
extern uint32_t aica_armrst;
extern void (*aica_sync)(uint32_t budget_left);

void aica_ensure(void);
int aica_register(uint32_t physical);
int aica_real_io(void);
int aica_log_on(void);
void aica_sync_bus(uint32_t address);
void aica_arm_boot(void);

/* the entry tracer (native_tick_trace.c) */
void vf3_native_trace_enter(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok);
void vf3_native_trace_leave(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok);
void vf3_native_trace_tail(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok);

#endif
