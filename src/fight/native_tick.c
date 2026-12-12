/* native_tick.c - run one fight scheduler tick on host code only (see native_tick.h). */
#include "fight/native_tick.h"
extern int vf3_matrix_family_readable(uint32_t entry, vf3_matrix_state *state,
                                      const vf3_ram_map *ram);

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/family_hooks.h"
#include "fight/matrix_family.h"
#include "fight/readable.h"
#include "native/display_bridge.h"
#include "sys/aica_arm.h"
#include "sys/aica_mixer.h"
#include "sys/aica_model.h"
#include "sys/asic_irq.h"
#include "sys/bios_syscall.h"
#include "sys/maple_hle.h"
#include "sys/sh4_irq.h"

#define TA_AREA_BASE 0x10000000u         /* area 4: Tile Accelerator FIFOs and texture memory */
#define TA_AREA_END  0x14000000u
#define GD_REG_BASE  0x005F7000u         /* the GD-ROM's register block */
#define GD_STATUS_DRDY 0x40u             /* the status register's DRDY bit */
#define GD_UNIT_STANDBY 0x02u            /* the unit status: the drive is stopped */
#define GUEST_RETURN_SENTINEL 0xDEAD0000u
#define SPG_VBLANK_IN_LINE 0x104u
#define BLOCK_BUDGET 1000000000u
/* An interrupt handler (a nested run) has no budget hook, so its budget is
 * its only end: the cap keeps a handler that waits for something that never
 * comes from hanging the port, and its failed PC says where it was. */
#define VF3_NATIVE_NESTED_BUDGET 4000000u

/* ---------------------------------------------------------------- loading */

/* A recording is a stream of 64-bit records: a marker word (low 16 bits 0xFA30 = entry registers,
 * 0xFA50 = RAM windows, 0xFA32 = exit registers, 0xFA60 = exit windows), then the payload. */
static int read_rec(FILE *f, uint64_t *v) { return fread(v, 8, 1, f) == 1; }

/* the extended bank (xfpc records) of the last loaded entry; zero when the capture carries none */
static uint32_t snapshot_xf[16];

void vf3_native_get_xf(uint32_t xf[16]) { memcpy(xf, snapshot_xf, sizeof snapshot_xf); }
void vf3_native_set_xf(const uint32_t xf[16]) { memcpy(snapshot_xf, xf, sizeof snapshot_xf); }

static int load_pair(const char *path, unsigned pair, int want_exit, uint32_t regs[37], uint8_t **ram);

int vf3_native_load_snapshot(const char *path, unsigned pair, uint32_t regs[37], uint8_t **ram)
{
    return load_pair(path, pair, 0, regs, ram);
}

/* ---------------------------------------------------------------- the machine around the tick */

#define AICA_RAM_BASE 0x00800000u
#define AICA_RAM_LEN 0x200000u

/* A guest store into the PVR2's texture memory.  The model intercepts it: the
 * hook gets the physical address, the value and the access size. */
void (*vf3_vram_store_hook)(uint32_t dest, uint32_t value, unsigned size);

/* The system bus' long mode bits: they pick the 32 bit or the 64 bit path of
 * the Tile Accelerator's texture memory window (0x11000000). */
void (*vf3_pvr_lmmode_hook)(uint32_t mode0, uint32_t mode1);

static struct {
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
} machine;

/* sound RAM (0x00800000): the loader reads the driver-published free size at 0x88. Kept outside `machine`, which nested runs copy */
static uint8_t aica_ram[AICA_RAM_LEN];

/* The AICA itself: its register file (0x00700000 on the SH-4's side), the
 * mixer over the sound RAM above, and the ARM7 that runs the game's sound
 * firmware.  The guest uploads SNDDRV.BIN into the sound RAM and releases the
 * ARM7 through ARMRST; the firmware publishes "INIT" at sound RAM +0x5C (the
 * word the loader polls), programs the channel slots through the register
 * file's ARM window, and services the SH-4's command ring.  The model is
 * built on first use so a tick that never touches the sound chip pays
 * nothing. */
static vf3_aica_model aica_model;
static vf3_aica_mixer aica_mixer;
static vf3_aica_arm aica_arm;
static int aica_up;
/* What the guest put into the driver's command ring (0x400..0x4FF) and how
 * much of the sound RAM above the driver's own area it filled.  The kit the
 * music driver plays lives at 0x86E54 and up (docs/re/sound_bgm.md), so a
 * write above 0x2000 is the game loading a voice set. */
static uint32_t aica_cmd_hist[256];
static uint64_t aica_ram_hi_writes, aica_ram_hi_bytes;
static void aica_ensure(void)
{
    if (aica_up) return;
    vf3_aica_init(&aica_model, aica_ram);
    vf3_aica_mixer_init(&aica_mixer, &aica_model);
    vf3_aica_arm_init(&aica_arm, &aica_model, &aica_mixer);
    aica_up = 1;
}
static int aica_register(uint32_t physical) { return physical >= 0x00700000u && physical < 0x00708000u; }

/* The ARM7 sound driver answers the SH-4 upload mailbox at 0x008000B0 (command, written by the SH-4) / 0x008000B4 (state,
 * written by the driver): the driver raises B4 once it is idle, the SH-4 sets B0 = 1, the driver clears B4 when it has taken
 * the data, the SH-4 clears B0. Poll counts measured in the emulator from savestate 21 (docs/re/phase4_findings.md). */
#define AICA_MBOX_CMD 0x008000B0u
#define AICA_MBOX_STATE 0x008000B4u
#define AICA_MBOX_IDLE_POLLS 2223u
#define AICA_MBOX_BUSY_POLLS 5947u
static unsigned aica_mbox_polls;
/* The upload engine: the SH-4 writes source / destination / length to 0x90 / 0x94 / 0x98 and polls 0x98, which reads back the
 * length until the driver has copied it. Emulator state 27: 325,867 and 315,413 busy reads for two 0x25EB0-byte uploads,
 * about 2.1 reads per byte. */
#define AICA_UPLOAD_LEN 0x00800098u
#define AICA_UPLOAD_POLLS_PER_BYTE_X10 21u
static uint32_t aica_upload_len;
static uint64_t aica_upload_polls_left;

/* ---- a native-path render proof: seed the host's AICA state from the
 * reference fixture and step it through the host's own mix loop.  The
 * mixer replay test (tests/aica_mixer_replay.c) proves the mixer by itself;
 * this arm makes the *host's* render function (vf3_native_aica_mix, the one
 * the SDL3 port feeds its stream and its --wav-out tape) play the same
 * reference PCM, so the two links - mixer correct, host loop correct - are
 * both shown.  aica_replay_writes[] is NULL in a normal run, so the mix
 * loop's branch is a single pointer check per frame. */
static uint8_t *aica_replay_writes;   /* 20 bytes per write: tick,kind,at,value,size */
static uint32_t aica_replay_count, aica_replay_index;

static uint32_t aica_rep_r32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void aica_replay_seed(const uint8_t *registers, const uint8_t *ram,
                             const uint8_t *channels)
{
    unsigned slot;
    aica_ensure();
    memcpy(aica_model.reg, registers, VF3_AICA_REG_SIZE);
    memcpy(aica_ram, ram, VF3_AICA_RAM_SIZE);
    vf3_aica_mixer_decode_all(&aica_mixer);
    for (slot = 0; slot < VF3_AICA_SLOT_COUNT; ++slot) {
        const uint8_t *p = channels + (size_t)slot * 72u;
        vf3_aica_mixer_channel c;
        memset(&c, 0, sizeof c);
        c.sa = aica_rep_r32(p + 0);
        c.ca = aica_rep_r32(p + 4);
        c.step = aica_rep_r32(p + 8);
        c.s0 = (int32_t)aica_rep_r32(p + 12);
        c.s1 = (int32_t)aica_rep_r32(p + 16);
        c.looped = p[20];
        c.adpcm_quant = (int32_t)aica_rep_r32(p + 21);
        c.adpcm_loop_quant = (int32_t)aica_rep_r32(p + 25);
        c.adpcm_loop_prev = (int32_t)aica_rep_r32(p + 29);
        c.adpcm_in_loop = p[33];
        c.noise_state = aica_rep_r32(p + 34);
        c.aeg_value = (int32_t)aica_rep_r32(p + 38);
        c.aeg_state = p[42];
        c.feg_value = aica_rep_r32(p + 46);
        c.feg_state = p[50];
        c.feg_prev1 = (int32_t)aica_rep_r32(p + 54);
        c.feg_prev2 = (int32_t)aica_rep_r32(p + 58);
        c.feg_fract = (int32_t)aica_rep_r32(p + 62);
        c.lfo_counter = aica_rep_r32(p + 66);
        c.lfo_state = p[70];
        c.enabled = p[71];
        vf3_aica_mixer_channel_load(&aica_mixer, slot, &c);
    }
}

/* Seed the host's AICA state from the mixer fixture and arm the replay. */
void vf3_native_aica_replay_init(const uint8_t *registers, const uint8_t *ram,
                                 const uint8_t *channels, const uint8_t *writes,
                                 uint32_t write_count)
{
    free(aica_replay_writes);
    aica_replay_writes = NULL;
    if (registers && ram && channels) {
        aica_replay_seed(registers, ram, channels);
        if (writes && write_count) {
            aica_replay_writes = malloc((size_t)write_count * 20u);
            if (aica_replay_writes) memcpy(aica_replay_writes, writes, (size_t)write_count * 20u);
        }
    }
    aica_replay_count = write_count;
    aica_replay_index = 0;
}

/* Seed the *live* ARM7 (the else branch of vf3_native_aica_mix's loop, the
 * one a normal run takes) from the reference savestate's ARM7 CPU, so the
 * native interpreter re-executes the same firmware from the same PC with the
 * same cadence.  The blob is written by tools/aica_state.py's caller:
 *   49 u32 flycast arm_Reg[] (arm7.h Arm7Reg order)
 *   6  u32 timer words        (timer0..2 c_step,m_step)
 *   4  u32 irq flags          (aica_reg_L, e68k_reg_L, aica_interr, e68k_out)
 * The register file and sound RAM come from the mixer fixture (the same start
 * state), so this is the render-path half of the runtime audio proof: with
 * the replay *not* armed, the host's own mix loop runs the ARM7 forward. */
void vf3_native_aica_live_seed(const uint8_t *seed, uint32_t words)
{
    uint32_t arm[49];
    unsigned n = 0, i;
    vf3_arm7 *cpu;
    aica_ensure();
    if (!seed) return;
    if (words < 64) return;             /* 49 arm + 6 timer + 9 tail */
    for (i = 0; i < 49; ++i) arm[i] = aica_rep_r32(seed + i * 4u);
    n = 49;
    cpu = &aica_arm.cpu;

    for (i = 0; i < 13; ++i) cpu->r[i] = arm[i];        /* r0..r12 */
    cpu->r[13] = arm[13];                                /* sp */
    cpu->r[14] = arm[14];                                /* lr */
    /* Flycast keeps the ARM pipeline PC and its NZCV flags in separate
     * Arm7Reg slots: RN_PC is the architectural R15 value, while
     * R15_ARM_NEXT is the address of the next instruction to fetch; the
     * current condition flags live in RN_PSR_FLAGS. The interpreter stores
     * its fetch address and flags together in r[15]/cpsr. */
    cpu->r[15] = arm[46];                                /* R15_ARM_NEXT */
    cpu->cpsr = (arm[16] & 0x0FFFFFFFu) | (arm[45] & 0xF0000000u);
    cpu->spsr = arm[17];

    /* banked r13/r14/spsr: idx 0 USR, 1 FIQ, 2 IRQ, 3 SVC, 4 ABT, 5 UND */
    cpu->bank_r13[0] = arm[26]; cpu->bank_r14[0] = arm[27];  /* USR */
    cpu->bank_r13[1] = arm[42]; cpu->bank_r14[1] = arm[43];
    cpu->bank_spsr[1] = arm[44];                              /* FIQ */
    cpu->bank_r13[2] = arm[18]; cpu->bank_r14[2] = arm[19];
    cpu->bank_spsr[2] = arm[20];                              /* IRQ */
    cpu->bank_r13[3] = arm[28]; cpu->bank_r14[3] = arm[29];
    cpu->bank_spsr[3] = arm[30];                              /* SVC */
    cpu->bank_r13[4] = arm[31]; cpu->bank_r14[4] = arm[32];
    cpu->bank_spsr[4] = arm[33];                              /* ABT */
    cpu->bank_r13[5] = arm[34]; cpu->bank_r14[5] = arm[35];
    cpu->bank_spsr[5] = arm[36];                              /* UND */
    for (i = 0; i < 5; ++i) cpu->fiq_r8[i] = arm[37 + i];     /* FIQ r8..r12 */
    for (i = 0; i < 5; ++i) cpu->usr_r8[i] = arm[8 + i];      /* USR r8..r12 */

    for (i = 0; i < 3; ++i) {
        aica_arm.timer[i].c_step = aica_rep_r32(seed + (n + i * 2u) * 4u);
        aica_arm.timer[i].m_step = aica_rep_r32(seed + (n + i * 2u + 1u) * 4u);
    }
    n += 6;
    aica_arm.aica_reg_L = aica_rep_r32(seed + n * 4u);
    aica_arm.reg_L     = aica_rep_r32(seed + (n + 1u) * 4u);
    aica_arm.aica_interr = (int)aica_rep_r32(seed + (n + 2u) * 4u);
    aica_arm.e68k_out    = (int)aica_rep_r32(seed + (n + 3u) * 4u);
    aica_arm.running = 1;                /* ARMRST released in the reference */
    /* Flycast's active ARM7 recompiler budgets each sample from CYCL_CNT:
     * it adds 512, retires blocks while the counter is positive, and stores
     * the signed remainder in that slot. vf3_arm7_run uses the opposite-sign
     * phase (negative means instructions are due), so invert the captured
     * CYCL_CNT instead of using the interpreter-only arm7ClockTicks tail. */
    cpu->arm7_clock_ticks = -(int32_t)arm[48];
    aica_arm.samples = 0;
    aica_arm.reg_writes = 0;
    aica_arm.channel_writes = 0;
    aica_arm.fiq_count = 0;
    aica_arm.last_pc = arm[15];
}

/* Two handshakes the port used to answer for the driver, written when there
 * was no ARM7 to answer them: 0x00800098 is the upload engine's length (the
 * driver clears it once it has copied the block) and 0x008000B4 is the
 * driver's ready line.  The firmware is real now, so `VF3_REAL_IO=1` stops the
 * port answering and lets the ARM7 do its own job.  It is an experiment, not
 * the default: it says whether the driver implements both, and a guest that
 * then spins on 0x98 says that it does not. */
static int aica_real_io(void)
{
    static int on = -1;
    if (on < 0) on = getenv("VF3_REAL_IO") ? 1 : 0;
    return on;
}

/* The ARM7's reset register.  The SH-4 reaches the AICA's register file in
 * area 0 (0x00700000..0x00707FFF, the emulator's map in sb_mem.cpp) and the
 * ARM reset sits at 0x00702C00 (aica_if.cpp: ARMRST, `arm::enable(ARMRST == 0)`).
 * Writing 0 releases the ARM7, which then runs the sound driver the guest has
 * just uploaded into the sound RAM; writing 1 holds it in reset.
 *
 * The release runs the real firmware on the ARM7 interpreter (sys/arm7.c,
 * sys/aica_arm.c).  Its start-up publishes both words the guest waits for:
 * the "INIT" signature at sound RAM +0x5C (the loader polls exactly that
 * word, 0x0C040656) and the free-size limit at +0x88 (the loader checks the
 * file it is about to upload against it, 0x0C0401D4).  Both are the driver's
 * own, not constants of the model - the reference savestate happens to carry
 * the same 0x1E0000 the firmware computes.  docs/re/boot_arm7_wait.md. */
#define AICA_REG_ARMRST 0x00702C00u
static uint32_t aica_armrst;           /* the register as the guest left it */
static int aica_log_on(void) { return getenv("VF3_AICALOG") != NULL; }
static void (*aica_sync)(uint32_t budget_left);
static uint32_t (*spg_status)(uint32_t budget_left);
static uint32_t (*ta_itp_current)(void);

void vf3_native_aica_set_sync(void (*sync)(uint32_t budget_left)) { aica_sync = sync; }
void vf3_native_set_spg_status(uint32_t (*sample)(uint32_t budget_left)) { spg_status = sample; }
void vf3_native_set_ta_itp_current(uint32_t (*read_current)(void)) { ta_itp_current = read_current; }

static void aica_sync_bus(uint32_t address)
{
    if (aica_sync && vf3_family_budget_hook && machine.cur &&
        (aica_register(address) || (address >= AICA_RAM_BASE && address - AICA_RAM_BASE < AICA_RAM_LEN)))
        aica_sync(machine.cur->budget);
}

/* The ARM7's start-up: the driver image has to be in the sound RAM (the guest
 * uploads it before it releases the reset), and its identification field (the
 * "AM2/AICAsoundDrv..." string the driver carries at offset 0x20) is what
 * tells the model that a driver is there at all.  The firmware needs ~215,000
 * cycles to reach INIT; the budget is a safety net, not a schedule. */
static void aica_arm_boot(void)
{
    unsigned i;
    int identified = 0;
    for (i = 0x20; i < 0x40; ++i)
        if (aica_ram[i] >= 0x20 && aica_ram[i] < 0x7f) { identified = 1; break; }
    aica_ensure();
    if (!identified) return;            /* no driver: the ARM7 would run noise */
    if (vf3_aica_arm_release(&aica_arm, 4000000u)) {
        if (aica_log_on())
            fprintf(stderr, "aica: ARM7 up after %llu cycles / %llu samples, "
                    "%u FIQ, %llu register writes, status %08x size %08x\n",
                    (unsigned long long)aica_arm.cpu.cycles,
                    (unsigned long long)aica_arm.samples, aica_arm.fiq_count,
                    (unsigned long long)aica_arm.reg_writes,
                    vf3_aica_arm_word(&aica_arm, 0x5C),
                    vf3_aica_arm_word(&aica_arm, 0x88));
    } else if (aica_log_on()) {
        fprintf(stderr, "aica: ARM7 did not publish INIT (pc %08x, "
                "%llu cycles)\n", aica_arm.cpu.last_pc,
                (unsigned long long)aica_arm.cpu.cycles);
    }
}

/* The game's free-running frame clock: TMU channel 0 (TCNT0, 0xFFD8000C, read through the 0x1Fxxxxxx mirror after the
 * driver masks with 0x1FFFFFFF). The init at 0x8C039C10 starts all three channels from 0xFFFFFFFF with TCR = 2; the
 * emulator's TCNT0 counts down by 13,033 per frame (3,336,670 cycles / 256). The frame loop (0x8C059B48), the vblank
 * handler (0x8C063C40) and the ASIC handler (0x8C06402C) sample it and store old - new as the frame delta, so a reader
 * that always returns 0 makes every timed wait last for ever. Off by default: the fight ticks never read it. */
static int tmu_on;
static uint64_t tmu_cycles;

void vf3_native_enable_tmu(void) { tmu_on = 1; }
void vf3_native_tmu_advance(uint32_t cycles) { if (tmu_on) tmu_cycles += cycles; }
void vf3_native_tmu_set(uint32_t tcnt)
{
    /* tcnt = 0xFFFFFFFF - cycles/256, so seed the cycle accumulator from the value the savestate sampled last. */
    tmu_cycles = (uint64_t)(0xFFFFFFFFu - tcnt) << 8;
}

/* The SH-4's on-chip registers (area 7, 0xFF000000..): the BSC, the DMAC, the TMU, the SCIF.
 * The startup writes them and reads them back (the DMAOR handshake loops until the
 * value it wrote is the value it reads), so a register that is not modelled holds
 * what was written to it. */
static uint8_t onchip_regs[0x01000000];
static int is_onchip(uint32_t address) { return (address & 0x1F000000u) == 0x1F000000u; }

static uint16_t bsc_port_a(void)
{
    /* Dreamcast BSC port A, with the composite cable used by the reference
     * boot. Bits 8-9 are external cable inputs. The low input bits depend on
     * the port configuration and output latch (Flycast bsc.cpp). */
    const unsigned control = onchip_regs[0x80002Cu] & 0x0fu;
    const unsigned data = onchip_regs[0x800030u] & 0x0fu;
    const int inputs_high = control == 0x8u || (control == 0xbu && data != 2u) ||
                            (control == 0xcu && data == 2u);
    return (3u << 8) | (inputs_high ? 3u : 0u);
}

static const uint8_t *bios_image;
static size_t bios_len;
void vf3_native_set_bios(const uint8_t *image, size_t len) { bios_image = image; bios_len = len; }

static uint32_t device_read(void *context, uint32_t address, unsigned size)
{
    (void)context; (void)size;
    aica_sync_bus(address & 0x1FFFFFFFu);
    if (bios_image && (address & 0x1FFFFFFFu) < 0x00200000u && (address & 0x1FFFFFFFu) + size <= bios_len) {
        uint32_t v = 0;
        memcpy(&v, bios_image + (address & 0x1FFFFFFFu), size > 4 ? 4 : size);
        return v;
    }
    ++machine.reads;
    if (getenv("VF3_DEVLOG")) fprintf(stderr, "devread %08x size %u pc %08x\n", address, size, machine.cur ? machine.cur->pc : 0);
    if (tmu_on && (address & 0x1FFFFFFFu) == 0x1FD8000Cu)   /* TCNT0: counts down at CPU/256 */
        return (uint32_t)(0xFFFFFFFFu - (tmu_cycles >> 8));
    if ((address & 0x1FFFFFFFu) == 0x1F800030u) return bsc_port_a();   /* BSC PDTRA */
    /* The SH-4's CCN INTEVT register (0x1F000028; the cached view 0xFF000028
     * masks to the same word).  An accepted interrupt writes it
     * (sys/sh4_irq.c) and the guest's kernel reads it to find the handler;
     * the reference's Do_Interrupt assigns CCN_INTEVT the same way. */
    if ((address & 0x1FFFFFFFu) == 0x1F000028u) return vf3_sh4_intevt;
    /* PVR SPG_STATUS: the vertical-blank handler samples the scanline (low 10 bits) it was raised on. The emulator's
     * recording shows line 260 (0x104) at the vblank-in interrupt; the run models no beam, so that is what a read
     * inside the interrupt sees. */
    if ((address & 0x1FFFFFFFu) == AICA_REG_ARMRST) return aica_armrst;
    if (aica_register(address & 0x1FFFFFFFu)) {
        aica_ensure();
        return vf3_aica_read(&aica_model, (address & 0x1FFFFFFFu) - 0x00700000u, size);
    }
    if (!aica_sync && !aica_real_io() && (address & 0x1FFFFFFFu) == AICA_UPLOAD_LEN) {
        if (!aica_upload_polls_left) return 0;
        --aica_upload_polls_left;
        return aica_upload_len;
    }
    if (!aica_sync && !aica_real_io() && (address & 0x1FFFFFFFu) == AICA_MBOX_STATE) {
        uint32_t cmd;
        memcpy(&cmd, aica_ram + (AICA_MBOX_CMD - AICA_RAM_BASE), 4);
        ++aica_mbox_polls;
        return cmd ? (aica_mbox_polls >= AICA_MBOX_BUSY_POLLS ? 0u : 1u) : (aica_mbox_polls >= AICA_MBOX_IDLE_POLLS ? 1u : 0u);
    }
    if ((address & 0x1FFFFFFFu) >= AICA_RAM_BASE && (address & 0x1FFFFFFFu) - AICA_RAM_BASE + size <= AICA_RAM_LEN) {
        uint32_t v = 0;
        memcpy(&v, aica_ram + ((address & 0x1FFFFFFFu) - AICA_RAM_BASE), size > 4 ? 4 : size);
        return v;
    }
    /* The SDK startup (0x8C010100) takes the board configuration from a byte
     * the G2 bus answers at 0xA30100C0 when the BIOS' system area (0x8C000070)
     * does not hold "00".  The reference's startup leaves 0x8F at 0x0C00F71C,
     * bit 7 of which releases the startup's command loop. */
    if ((address & 0x1FFFFFFFu) == 0x030100C0u) return 0x8Fu;
    /* SCIF SCFSR2: transmit empty and transmit end, nothing received. */
    if ((address & 0x1FFFFFFFu) == 0x1FE80010u) return 0x60u;
    /* PVR2 ID and revision: the video init (0x8C063446) takes its mode from them */
    if ((address & 0x1FFFFFFFu) == 0x005F8000u) return 0x17FD11DBu;
    if ((address & 0x1FFFFFFFu) == 0x005F8004u) return 0x11u;
    /* Holly's system-bus revision selects the retail TA memory layout. */
    if ((address & 0x1FFFFFFFu) == 0x005F689Cu && spg_status) return 0x0Bu;  /* SB_SBREV */
    if ((address & 0x1FFFFFFFu) == 0x005F6C18u) return machine.maple_mdst;   /* SB_MDST */
    if ((address & 0x1FFFFFFFu) == 0x005F810Cu) {
        if (spg_status && machine.cur) return spg_status(machine.cur->budget);
        return SPG_VBLANK_IN_LINE;
    }
    /* TA_ITP_CURRENT supplies the SDK's background parameter destination. */
    if ((address & 0x1FFFFFFFu) == 0x005F8138u && ta_itp_current)
        return ta_itp_current();
    uint32_t asic_value;
    if (vf3_asic_irq_read(&machine.asic_irq, address & 0x1FFFFFFFu, &asic_value)) {
        if ((address & 0x1FFFFFFFu) == 0x005F6900u && (asic_value & ~8u) && getenv("VF3_ASICLOG"))
            fprintf(stderr, "istnrm read %08x\n", asic_value);
        return asic_value;
    }
    if ((address & 0x1FFFFFFFu) >= GD_REG_BASE && (address & 0x1FFFFFFFu) < GD_REG_BASE + 0x120u) {
        /* The GD-ROM's own register block.  The game's GDFS driver drives the
         * drive through these registers (the BIOS syscall the loader uses is
         * a different door), so the port has to answer them: a drive that is
         * present and idle reports DRDY, and its unit status is "standby".
         * With every register reading as zero the driver concluded the drive
         * was not there and the boot never read a file. */
        const uint32_t a = address & 0x1FFFFFFFu;
        if (a == 0x005F7018u || a == 0x005F709Cu) return machine.gd_status;   /* ALTSTAT / STATUS */
        if (a == 0x005F708Cu) return machine.gd_unit_status;                 /* SECTNUM */
        return 0;
    }
    if (is_onchip(address)) {
        uint32_t v = 0;
        memcpy(&v, onchip_regs + (address & 0x00FFFFFFu), size > 4 ? 4 : size);
        return v;
    }
    return 0;
}

/* The store queue's flush into the Tile Accelerator: the display commands. */
static void ta_flush(const uint32_t *words, unsigned n);

/* The SH-4's DMA channel 2 copying into the PVR2.
 *
 * The game uses this path for the display commands that do not go through the
 * store queue.  The source is in the main RAM, the destination is in the
 * PVR2: below 0x11000000 it is the Tile Accelerator's own area (the first
 * 8 MB is the polygon stream, the display commands), above it is the VRAM.
 *
 * The reference hands the Tile Accelerator every block it copied - it takes
 * them four at a time - so the port does the same.
 */
static void dma2_ch2_transfer(void)
{
    const uint32_t src = machine.dmac_sar2 & 0x1FFFFFE0u;
    const uint32_t dst = machine.sb_c2dstat & 0x01FFFFE0u;
    const uint32_t len = machine.sb_c2dlen;

    if ((src >> 26) == 3u && len) {
        const uint32_t off = src & 0x00FFFFFFu;   /* the main RAM is 16 MB at 0x0C000000 */
        if (off + len <= VF3_NATIVE_RAM_LEN) {
            if ((dst & 0x01000000u) == 0u && (dst & 0x800000u) == 0u) {
                /* the polygon stream: the display commands.  The hardware takes
                 * the copied blocks four at a time and hands all of them to the
                 * Tile Accelerator. */
                const unsigned blocks = len / 32u;
                for (unsigned b = 0; b < blocks; ++b) {
                    uint32_t buf[8];
                    const uint8_t *p = machine.ram + off + b * 32u;
                    for (unsigned w = 0; w < 8; ++w)
                        buf[w] = ((uint32_t)p[w * 4 + 3] << 24) | ((uint32_t)p[w * 4 + 2] << 16) |
                                 ((uint32_t)p[w * 4 + 1] << 8) | (uint32_t)p[w * 4];
                    ta_flush(buf, 8);
                }
            }
            else if ((dst & 0x01000000u) && vf3_vram_hook) {
                /* 0x11000000 and up is the VRAM, in its 64 bit view */
                for (uint32_t o = 0; o + 4u <= len; o += 4u) {
                    const uint8_t *p = machine.ram + off + o;
                    vf3_vram_hook(0x10000000u | ((dst + o) & 0x01FFFFFFu),
                                  (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
                }
            }
            /* the YUV converter (0x10800000) is not modelled yet */
        }
    }
    machine.sb_c2dlen = 0;
    machine.sb_c2dstat = 0;
    machine.dmac_chcr2 |= 0x0200u;      /* the transfer ended */
    machine.dmac_dmatcr2 = 0;
    vf3_native_raise_asic(0x00080000u);  /* the ch2-DMA end interrupt (bit 19) */
}

static void device_write(void *context, uint32_t address, unsigned size, uint32_t value)
{
    (void)context; (void)size;
    aica_sync_bus(address & 0x1FFFFFFFu);
    ++machine.writes;
    if (is_onchip(address)) memcpy(onchip_regs + (address & 0x00FFFFFFu), &value, size > 4 ? 4 : size);
    /* INTEVT is a plain word in the CCN register file (the reference keeps it
     * in the same array as the other CCN registers), so a guest write lands
     * where a read takes it instead of in the generic on-chip copy. */
    if ((address & 0x1FFFFFFFu) == 0x1F000028u) vf3_sh4_intevt = value;
    if (getenv("VF3_DEVLOG")) fprintf(stderr, "devwrite %08x size %u value %08x%c", address, size, value, 10);
    if (tmu_on && (address & 0x1FFFFFFFu) == 0x1FD8000Cu)   /* a guest write re-seeds TCNT0 */
        tmu_cycles = (uint64_t)(0xFFFFFFFFu - value) << 8;    if ((address & 0x1FFFFFFFu) == AICA_MBOX_CMD) aica_mbox_polls = 0;
    if ((address & 0x1FFFFFFFu) == AICA_REG_ARMRST) {
        aica_armrst = value & 1u;
        if (aica_sync) {
            aica_ensure();
            if (aica_armrst) vf3_aica_arm_reset(&aica_arm);
            else aica_arm.running = 1;
        } else if (!aica_armrst) {
            aica_arm_boot();
        }
    }
    if (aica_register(address & 0x1FFFFFFFu)) {
        /* The register file: one writer's window on one chip.  The SH-4's
         * writes and the ARM7's own go through the same semantics (timers,
         * SCI/MCI, the key-on trigger), so a register the guest programs
         * directly behaves exactly like one the firmware programs. */
        aica_ensure();
        if (aica_log_on())
            fprintf(stderr, "aica sh4 wr %04x = %08x / %u\n",
                    (unsigned)((address & 0x1FFFFFFFu) - 0x00700000u),
                    value, size);
        vf3_aica_arm_note_write(&aica_arm, (address & 0x1FFFFFFFu) - 0x00700000u,
                                value, size);
    }
    if ((address & 0x1FFFFFFFu) == AICA_UPLOAD_LEN) {
        aica_upload_len = value;
        aica_upload_polls_left = (uint64_t)value * AICA_UPLOAD_POLLS_PER_BYTE_X10 / 10u;
    }
    if ((address & 0x1FFFFFFFu) >= AICA_RAM_BASE && (address & 0x1FFFFFFFu) - AICA_RAM_BASE + size <= AICA_RAM_LEN) {
        if (aica_log_on() && aica_up && aica_arm.running) {
            const uint32_t off = (address & 0x1FFFFFFFu) - AICA_RAM_BASE;
            if (off < 0x800u || (off >= 0x400u && off < 0x500u))
                fprintf(stderr, "aica sh4 ram %04x = %08x / %u pc %08x sample %llu\n", off,
                        value, size, machine.cur ? machine.cur->pc : 0u,
                        (unsigned long long)aica_arm.samples);
        }
        {
            const uint32_t off = (address & 0x1FFFFFFFu) - AICA_RAM_BASE;
            if (off >= 0x400u && off < 0x500u)
                ++aica_cmd_hist[value & 0xFFu];
            if (off >= 0x2000u) {
                ++aica_ram_hi_writes;
                aica_ram_hi_bytes += size;
            }
        }
        memcpy(aica_ram + ((address & 0x1FFFFFFFu) - AICA_RAM_BASE), &value, size > 4 ? 4 : size);
    }
    if ((address & 0x1FFFFFFFu) == 0x005F6C04u) machine.maple_list = value;
    if ((address & 0x1FFFFFFFu) == 0x005F6C18u && (value & 1u)) {
        /* The Maple-DMA start.  The reference runs the transfer the moment the
         * guest writes it (Flycast's maple_SB_MDST_Write -> maple_DoDma), so
         * the answer is in the guest's memory before the guest reads it; the
         * port used to wait for the next vblank, and the guest's poll of
         * SB_MDST (which the port answered with zero) let it read the reply
         * buffer before the model had written it. */
        ++machine.maple_started;
        machine.maple_mdst = 1;
        if (getenv("VF3_MAPLEPC")) {
            /* The guest's return addresses, from the stack it has pushed.
             * The function that asks for the next block of the card's
             * directory chain is one of them, so this is how the chain walk
             * is located (docs/re/boot_data_blocked.md). */
            fprintf(stderr, "maple: start at %08x pc %08x\n", machine.maple_list, machine.cur ? machine.cur->pc : 0u);
            if (machine.cur && machine.ram) {
                const uint32_t sp = machine.cur->v[15];
                for (unsigned k = 0; k < 48u; ++k) {
                    const uint32_t a = (sp + 4u * k) & 0x0FFFFFFFu;
                    if (a < VF3_NATIVE_RAM_BASE || a + 4u > VF3_NATIVE_RAM_BASE + VF3_NATIVE_RAM_LEN) break;
                    uint32_t w;
                    memcpy(&w, machine.ram + (a - VF3_NATIVE_RAM_BASE), 4);
                    if (w >= 0x0C000000u && w < 0x0C100000u) fprintf(stderr, "  stack[%02u] %08x -> %08x\n", k, sp + 4u * k, w);
                }
            }
        }
        if (machine.ram) {
            const vf3_maple_pad pad = { machine.maple_buttons, machine.maple_rtrig, machine.maple_ltrig,
                                        machine.maple_joyx, machine.maple_joyy, machine.maple_joy2x, machine.maple_joy2y };
            vf3_maple_dma(machine.ram, VF3_NATIVE_RAM_BASE, VF3_NATIVE_RAM_LEN, machine.maple_list, &pad);
            machine.maple_mdst = 0;
            vf3_native_raise_asic(ASIC_MAPLE_END);
        }
    }
    /* The SH-4's DMA channel 2 and the SB's channel 2: the game copies a
     * block of main RAM into the PVR2 with them.  The copy runs when the SB's
     * ch2 start register is written with bit 0. */
    if ((address & 0x1FFFFFFFu) == 0x1FA00020u) machine.dmac_sar2 = value;
    if ((address & 0x1FFFFFFFu) == 0x1FA00024u) machine.dmac_dar2 = value;
    if ((address & 0x1FFFFFFFu) == 0x1FA00028u) machine.dmac_dmatcr2 = value;
    if ((address & 0x1FFFFFFFu) == 0x1FA0002Cu) { machine.dmac_chcr2 = value; if (value & 1u) ++machine.dma2_started; }
    if ((address & 0x1FFFFFFFu) == 0x005F6800u) machine.sb_c2dstat = value;
    if ((address & 0x1FFFFFFFu) == 0x005F6804u) machine.sb_c2dlen = value;
    if ((address & 0x1FFFFFFFu) == 0x005F6808u && (value & 1u)) dma2_ch2_transfer();
    if (getenv("VF3_DMALOG") && ((address & 0x1FFFFFFFu) < 0x1FA00080u ||
                                 ((address & 0x1FFFFFFFu) >= 0x005F6800u && (address & 0x1FFFFFFFu) < 0x005F6820u)))
        fprintf(stderr, "dma: devwrite %08x = %08x%c", address, value, 10);
    vf3_asic_irq_write(&machine.asic_irq, address & 0x1FFFFFFFu, value);
    /* SB_LMMODE0/1 (the system bus' long mode bits): they pick the 32 bit or
     * the 64 bit path of the PVR2's texture memory window at 0x11000000. */
    if ((address & 0x1FFFFFFFu) == 0x005F6884u) {
        machine.sb_lmmode0 = value & 1u;
        if (vf3_pvr_lmmode_hook) vf3_pvr_lmmode_hook(machine.sb_lmmode0, machine.sb_lmmode1);
    }
    if ((address & 0x1FFFFFFFu) == 0x005F6888u) {
        machine.sb_lmmode1 = value & 1u;
        if (vf3_pvr_lmmode_hook) vf3_pvr_lmmode_hook(machine.sb_lmmode0, machine.sb_lmmode1);
    }
    if (vf3_pvr_reg_hook) {
        /* The PVR2's register file is 32 KB and the Dreamcast shows it through
         * several mirrors: the uncached 32 bit view at 0x005F8000, the 0xA0
         * area at 0xA05F8000 (the same bits, the mask drops the area), and the
         * cached view at 0x8C000000, which the store path folds to
         * 0x1F800000.  The palette RAM (at +0x1000) and the fog table (at
         * +0x200) live in the same 32 KB, and the game writes the palette
         * through the 0xA0 mirror - so the window has to be 32 KB wide, not
         * the 8 KB the old mask allowed: with it the palette was dropped and
         * every palette-textured primitive came out black. */
        const uint32_t a = address & 0x1FFFFFFFu;
        if ((a & 0x1FFF8000u) == 0x005F8000u || (a & 0x1FFF8000u) == 0x1F800000u)
            vf3_pvr_reg_hook(a & 0x7FFFu, value);
    }
    if (vf3_vram_store_hook) {
        /* A plain store into the texture memory.  The Dreamcast shows its
         * VRAM through two windows of area 1: the 64 bit path at 0x04000000
         * (the banks one after the other, the view the Tile Accelerator
         * samples) and the 32 bit path at 0x05000000 (the banks interleaved),
         * each with a mirror at 0x06000000 and 0x07000000.  The game uploads
         * its textures through the 32 bit path, so without it the model's VRAM
         * stays empty and every texture samples as black.  The Tile
         * Accelerator's own window at 0x11000000 (and 0x13000000) shows the
         * VRAM too; the system bus' long mode bits pick which path it is. */
        const uint32_t a = address & 0x1FFFFFFFu;
        if ((a >= 0x04000000u && a < 0x08000000u) ||
            (a >= 0x11000000u && a < 0x12000000u) ||
            (a >= 0x13000000u && a < 0x14000000u))
            vf3_vram_store_hook(a, value, size);
    }
    if ((address & 0x1FFFFFFFu) == 0x005F8014u) { ++machine.render_started; ++machine.render_starts_total; }
    /* A plain store into the PVR2 area is a VRAM or a register write, not a
     * display command: the Tile Accelerator only receives the store queue's
     * flushes (vf3_ta_flush_hook). */
    if (address < TA_AREA_BASE || address >= TA_AREA_END) return;   /* QACR, store-queue folds */
}

/* The store queue's flush into the Tile Accelerator: the display commands. */
static void ta_flush(const uint32_t *words, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) {
        if (machine.ta_len == machine.ta_cap) {
            machine.ta_cap = machine.ta_cap ? 2 * machine.ta_cap : 1u << 16;
            uint32_t *ta = realloc(machine.ta, machine.ta_cap * sizeof *ta);
            if (!ta) { machine.ta_cap = machine.ta_len = 0; return; }
            machine.ta = ta;
        }
        machine.ta[machine.ta_len++] = words[i];
    }
}

/* the oracle-derived table only knows entries the captured fight ticks called; every readable port is a function entry too
 * (the boot loader's own functions are not in the fight table)
 *
 * VF3_TRACE_ONLY=<hex>[,<hex>...] traces only the entries in the list: the
 * boot walks millions of instructions, and the interesting question is always
 * "did this one function run". */
static int trace_wanted(uint32_t entry)
{
    static int init;
    static uint32_t want[64];
    static unsigned nwant;
    if (!init) {
        init = 1;
        const char *e = getenv("VF3_TRACE_ONLY");
        for (; e && *e && nwant < 64; ) {
            char *end;
            const unsigned long v = strtoul(e, &end, 16);
            if (end == e) break;
            want[nwant++] = (uint32_t)v;
            e = end;
            while (*e == ',' || *e == ' ') ++e;
        }
    }
    if (!nwant) return 1;
    for (unsigned i = 0; i < nwant; ++i)
        if (want[i] == entry) return 1;
    return 0;
}

/* The mpdrv's device state, as the driver sees it: the two bus masks
 * (0x0C1A1A94 = the previous one, 0x0C1A1A98 = the current one, 0x0C1A1A9C
 * and 0x0C1A1AA0 the two "changed" sets), the first slot of the device table
 * (0x0C1B34D8, stride 0x148) and the first entry of the request queue
 * (0x0C1B20C0, stride 0x80).  The attach dispatcher (0x0C04C3A0) only calls a
 * device when the queue entry carries a handler, so a queue that was cleared
 * after the Maple callback registered it explains a missing attach. */
static void trace_mpdrv(const vf3_ram_map *ram)
{
    const uint32_t slot = 0x0C1B34D8u, queue = 0x0C1B20C0u;
    fprintf(stderr, "  mpdrv mask prev %08x cur %08x new %08x retry %08x",
            vf3_matrix_read(ram, 0x0C1A1A94u, 4), vf3_matrix_read(ram, 0x0C1A1A98u, 4),
            vf3_matrix_read(ram, 0x0C1A1A9Cu, 4), vf3_matrix_read(ram, 0x0C1A1AA0u, 4));
    fprintf(stderr, " | slot +8 %02x +30 %08x +34 %08x",
            (unsigned)(vf3_matrix_read(ram, slot + 8u, 4) & 0xFFu),
            vf3_matrix_read(ram, slot + 0x30u, 4), vf3_matrix_read(ram, slot + 0x34u, 4));
    fprintf(stderr, " | queue +4 %08x +8 %08x +74 %08x +78 %08x +7c %08x%c",
            vf3_matrix_read(ram, queue + 4u, 4), vf3_matrix_read(ram, queue + 8u, 4),
            vf3_matrix_read(ram, queue + 0x74u, 4), vf3_matrix_read(ram, queue + 0x78u, 4),
            vf3_matrix_read(ram, queue + 0x7Cu, 4), 10);
}

static void trace_enter(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok)
{
    (void)ok;
    if (!trace_wanted(entry)) return;
    if (entry == 0x0C046406u || entry == 0x0C04C3A0u || entry == 0x0C04C3C6u) trace_mpdrv(ram);
    fprintf(stderr, "enter %08x pr %08x sp %08x r4 %08x r5 %08x r6 %08x r7 %08x%c", entry, s->v[16], s->v[15], s->v[4], s->v[5], s->v[6], s->v[7], 10);
    if (entry == 0x0C040154u) fprintf(stderr, "  hdr r4 %08x [r4] %08x r5 %08x%c", s->v[4], vf3_matrix_read(ram, s->v[4], 4), s->v[5], 10);
    if (entry == 0x0C068FE4u) fprintf(stderr, "  scan r4 %08x%c", s->v[4], 10);
    if (entry == 0x0C06911Cu) fprintf(stderr, "  sc r4 %08x r5 %08x [0c113a0c] %08x fr4 %08x fr5 %08x%c", s->v[4], s->v[5], vf3_matrix_read(ram, 0x0C113A0Cu, 4), s->v[25], s->v[26], 10);
    if (entry == 0x0C06911Cu) fprintf(stderr, "  grid [29bcc4+1f0] %08x [29beb4] %08x [1b9610] %08x hdr %08x %08x %08x%c", vf3_matrix_read(ram, 0x0C29BCC4u + 0x1F0u, 4), vf3_matrix_read(ram, 0x0C29BEB4u, 4), vf3_matrix_read(ram, 0x0C1B9610u, 4), vf3_matrix_read(ram, 0x0CBCE800u, 4), vf3_matrix_read(ram, 0x0CBCE804u, 4), vf3_matrix_read(ram, 0x0CBCE808u, 4), 10);
    if (entry == 0x0C0A28D4u) fprintf(stderr, "  rec r4 %08x r5 %08x r6 %08x r7 %08x [r6+0..28] %08x %08x %08x %08x %08x %08x %08x %08x%c", s->v[4], s->v[5], s->v[6], s->v[7], vf3_matrix_read(ram, s->v[6], 4), vf3_matrix_read(ram, s->v[6] + 4, 4), vf3_matrix_read(ram, s->v[6] + 8, 4), vf3_matrix_read(ram, s->v[6] + 12, 4), vf3_matrix_read(ram, s->v[6] + 16, 4), vf3_matrix_read(ram, s->v[6] + 20, 4), vf3_matrix_read(ram, s->v[6] + 24, 4), vf3_matrix_read(ram, s->v[6] + 28, 4), 10);
    if (entry == 0x0C0A28D4u) fprintf(stderr, "  top [0c113a0c] %08x [0c113a18] %08x%c", vf3_matrix_read(ram, 0x0C113A0Cu, 4), vf3_matrix_read(ram, 0x0C113A18u, 4), 10);
    if (entry == 0x0C0A28D4u) fprintf(stderr, "  b0hdr %08x %08x %08x %08x %08x %08x %08x %08x%c", vf3_matrix_read(ram, 0x0C350000u, 4), vf3_matrix_read(ram, 0x0C350004u, 4), vf3_matrix_read(ram, 0x0C350008u, 4), vf3_matrix_read(ram, 0x0C35000Cu, 4), vf3_matrix_read(ram, 0x0C350010u, 4), vf3_matrix_read(ram, 0x0C350014u, 4), vf3_matrix_read(ram, 0x0C350018u, 4), vf3_matrix_read(ram, 0x0C35001Cu, 4), 10);
    if (entry == 0x0C035C60u) fprintf(stderr, "  [0c0ea314] %08x [0c0ea2ec] %08x%c", vf3_matrix_read(ram, 0x0C0EA314u, 4), vf3_matrix_read(ram, 0x0C0EA2ECu, 4), 10);
}

static void trace_leave(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok)
{
    (void)ram;
    if (!trace_wanted(entry)) return;
    fprintf(stderr, "leave %08x ok %d r0 %08x pc %08x%c", entry, ok, s->v[0], s->pc, 10);
}

/* A tail transfer: the dispatcher resumed at an address the guest reached
 * through a register-indirect jump, so the entry hook never saw it. */
static void trace_tail(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok)
{
    (void)ram; (void)ok;
    if (!trace_wanted(entry)) return;
    if (entry == 0x0C046406u || entry == 0x0C04C3A0u || entry == 0x0C04C3C6u) trace_mpdrv(ram);
    fprintf(stderr, "tail %08x r4 %08x r5 %08x r6 %08x r7 %08x%c",
            entry, s->v[4], s->v[5], s->v[6], s->v[7], 10);
}

static int call_target(uint32_t entry)
{
    /* 0x0C0A76AA calls this through a literal-loaded register. The captured
     * call-target inventory omitted it; its generated body hands off at
     * 0x0C0559B4 before returning to the call's actual continuation. */
    if ((entry & 0x1fffffffu) == 0x0c0558a0u) return 1;
    return vf3_native_call_target(entry) || vf3_readable_find(entry) != NULL;
}

static int readable_hook(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int *handled)
{
    if (machine.readable_root &&
        (entry & 0x1FFFFFFFu) == (machine.readable_root & 0x1FFFFFFFu)) {
        if (getenv("VF3_TRACE_ENTRIES")) fprintf(stderr, "readable C root %08x\n", entry);
        *handled = 1;
        return vf3_matrix_family_readable(entry, s, ram);
    }
    if (machine.generated_root &&
        (entry & 0x1FFFFFFFu) == (machine.generated_root & 0x1FFFFFFFu)) {
        *handled = 1;
        /* This root is carried by several adapters, but only c82_adapter
         * owns its complete body.  Selecting the first module whose PC set
         * contains it can tail-retry to this same root forever. */
        if ((entry & 0x1FFFFFFFu) == 0x0c0a7f5au &&
            vf3_c82_adapter_contains(entry))
            return vf3_c82_adapter(entry, s, ram);
        if (vf3_device_adapter_contains(entry))
            return vf3_device_adapter(entry, s, ram);
        if (vf3_motion_adapter_contains(entry))
            return vf3_motion_adapter(entry, s, ram);
        if (vf3_next_adapter_contains(entry))
            return vf3_next_adapter(entry, s, ram);
        return vf3_matrix_adapter(entry, s, ram);
    }
    /* REIOS MISC (vector 0x8C001008): the game registers its interrupt handlers with it (r4 = function, r5 = vector id,
     * r6 = handler). The native run takes its vblank handlers directly, so the registration is only recorded. It is answered
     * here, before the chain: the generated gate dispatch escalates 0x0C001000..F back to the family dispatcher, which would
     * recurse for ever on a gate nobody owns. */
    if ((entry & 0x0FFFFFFFu) == 0x0C001008u) {
        if (getenv("VF3_TRACE_ENTRIES")) fprintf(stderr, "bios misc r4=%u r5=%08x r6=%08x\n", s->v[4], s->v[5], s->v[6]);
        s->v[0] = 0;
        s->pc = s->v[16];
        *handled = 1;
        return 1;
    }
    /* BIOS ROM-font syscall stubs (0x8C04A5C0 address, 0x8C04A5D4 lock, 0x8C04A5E8 unlock: jmp @[0x8C0000B4] with r1 = function).
     * No BIOS image is loaded: the font lives at its fixed address, a lock is granted and an unlock succeeds. */
    switch (entry & 0x0FFFFFFFu) {
    case 0x0C04A5C0u: s->v[0] = 0xA0100020u; s->pc = s->v[16]; *handled = 1; return 1;
    case 0x0C04A5D4u:
    case 0x0C04A5E8u: s->v[0] = 0; s->pc = s->v[16]; *handled = 1; return 1;
    default: break;
    }
    /* The native walker is opt-in while its real-data coverage is developed. */
    if ((entry & 0x1fffffffu) == 0x0c048260u) {
        const char *native_display = getenv("VF3_NATIVE_DISPLAY_LIST");
        if (native_display && strcmp(native_display, "0") != 0) {
            int native_ok = vf3_native_display_bridge(s, ram);
            if (native_ok >= 0) { ++machine.readable_calls; ++machine.native_display_calls; *handled = 1; return native_ok; }
        }
    }
    const uint32_t saved_readable = machine.readable_entry;
    if (vf3_readable_find(entry)) machine.readable_entry = entry;
    const int ok = vf3_readable_override(entry, s, ram, handled);
    machine.readable_entry = saved_readable;
    if (*handled) ++machine.readable_calls;
    return ok;
}

/* The RAM the GD-ROM model writes into.
 *
 * The sector copy belongs to the RAM window of the call in progress: the
 * matrix chain hands the router a map, and the chain's REIOS stub serves the
 * GD-ROM vector from the drive attached to the native run.  Outside a call
 * (the scheduler stepping the drive between frames) the bytes belong to the
 * RAM image of the run in progress. */
static const vf3_ram_map *gd_map;

/* guest RAM behind the GD-ROM model: transfers land in the image of the run in progress */
static void gd_write(void *ctx, uint32_t addr, const uint8_t *data, uint32_t len)
{
    (void)ctx;
    if (gd_map) {
        for (uint32_t i = 0; i < len; ++i) vf3_matrix_write(gd_map, addr + i, data[i], 1u);
        return;
    }
    const uint32_t off = (addr & 0x0FFFFFFFu) - VF3_NATIVE_RAM_BASE;
    if (machine.ram && (addr & 0x0FFFFFFFu) >= VF3_NATIVE_RAM_BASE && off + len <= VF3_NATIVE_RAM_LEN)
        memcpy(machine.ram + off, data, len);
}

static uint32_t gd_mem_read(void *ctx, uint32_t addr) { return vf3_mem_u32((const vf3_ram_map *)ctx, addr); }
static void gd_mem_write(void *ctx, uint32_t addr, uint32_t v) { vf3_mem_set_u32((const vf3_ram_map *)ctx, addr, v); }

void vf3_native_set_stop(uint32_t pc) { machine.stop_pc = pc; }
void vf3_native_set_extra_stop(uint32_t pc) { machine.extra_stop = pc; }
void vf3_native_set_generated_root(uint32_t entry) { machine.generated_root = entry; }
void vf3_native_set_readable_root(uint32_t entry) { machine.readable_root = entry; }
void vf3_native_set_budget(unsigned steps) { machine.budget = steps; }
void vf3_native_raise_asic(uint32_t mask) { machine.asic_irq.pending |= mask; }
int vf3_native_gd_attached(void) { return machine.gd != NULL; }
void vf3_native_aica_poke(uint32_t offset, uint32_t value) { if (offset <= AICA_RAM_LEN - 4) memcpy(aica_ram + offset, &value, 4); }

/* ---- the missing song registration (docs/re/arm7_audio_conclusion.md) ----
 * The guest uploads the music kits into sound RAM but never registers them in
 * the driver's 0xc300 context table, so the A9/AB track walker (firmware
 * 0x671c) can never match and no voice is keyed (6770 stayed 0, keyed 0 across
 * full runs).  This model-level registration scans sound RAM for the loaded
 * packages' "DTPK" magic and mirrors, into the free 0xc300 context slots, what
 * the driver's own registration would have written (the reference state holds
 * the same seven bases in those slots).  VF3_NOREG=1 turns it off so the
 * faithful port can be compared against. */
static int aica_reg3_done;
static int aica_noreg(void)
{
    static int on = -1;
    if (on < 0) on = getenv("VF3_NOREG") ? 1 : 0;
    return on;
}
/* register every package whose "DTPK" magic has landed, into the first free
 * context slot.  The scan is *not* gated on a prior registration (aica_reg3_done
 * only records that at least one registration happened): the game loads more
 * packages as the fight advances, and a package that lands later must still be
 * registered for the BGM walker to match it.  Each magic base is registered
 * into a distinct free slot; re-scanning is harmless (already-taken slots are
 * skipped, and the same base is never written twice). */
static void aica_register_kit(void)
{
    uint32_t a;
    unsigned i;
    if (!aica_up || aica_noreg()) return;
    for (a = 0x10000u; a < 0x1F0000u - 4u; a += 4u) {
        if (aica_ram[a] != 0x44 || aica_ram[a + 1] != 0x54 ||
            aica_ram[a + 2] != 0x50 || aica_ram[a + 3] != 0x4B)
            continue;
        /* already registered? */
        for (i = 0; i < 8u; ++i) {
            uint32_t off = 0xc300 + 0x20u * i;
            uint32_t have = (uint32_t)(aica_ram[off] | (aica_ram[off + 1] << 8) |
                          (aica_ram[off + 2] << 16) | (aica_ram[off + 3] << 24));
            if (have == a) break;       /* already there */
        }
        if (i < 8u) continue;
        for (i = 0; i < 8u; ++i) {
            uint32_t off = 0xc300 + 0x20u * i;
            if (aica_ram[off] | aica_ram[off + 1] | aica_ram[off + 2] | aica_ram[off + 3])
                continue;               /* taken */
            aica_ram[off] = (uint8_t)(a);
            aica_ram[off + 1] = (uint8_t)(a >> 8);
            aica_ram[off + 2] = (uint8_t)(a >> 16);
            aica_ram[off + 3] = (uint8_t)(a >> 24);
            aica_reg3_done = 1;
            fprintf(stderr, "aica: registered package 0x%05x at slot %u (0x%04x)\n",
                    a, i, off);
            break;
        }
    }
}

/* The chip's stereo frame: `frames` samples of (left, right), interleaved,
 * mixed from the channels the register file holds.  The caller decides how
 * many samples one of its frames carries (44,100 Hz over the guest's 60 Hz
 * field is 735). */
void vf3_native_aica_mix(int16_t *dst, unsigned frames)
{
    unsigned i;
    static int32_t peak;                /* the loudest sample since the last report */
    aica_ensure();
    if (!aica_sync) aica_register_kit();
    if (aica_log_on()) {
        static unsigned fields;
        static uint64_t samples;
        const unsigned field = aica_sync ? (unsigned)(samples / 735u) : fields++;
        const int report = aica_sync ? samples / 88200u != (samples + frames) / 88200u : (field % 120u) == 0u;
        samples += frames;
        if (report) {
            unsigned slot, keyed = 0;
            for (slot = 0; slot < VF3_AICA_SLOT_COUNT; ++slot)
                keyed += aica_model.keyed[slot] ? 1u : 0u;
            fprintf(stderr, "aica mix: field %u samples %llu keyed %u "
                    "arm pc %08x writes %llu (chan %llu) fiq %u latch %d "
                    "sci %04x pd %04x q %08x/%08x [%08x %08x %08x %08x]\n",
                    field, (unsigned long long)aica_arm.samples, keyed,
                    aica_arm.cpu.last_pc,
                    (unsigned long long)aica_arm.reg_writes,
                    (unsigned long long)aica_arm.channel_writes,
                    aica_arm.fiq_count, aica_arm.e68k_out,
                    (unsigned)(aica_model.reg[0x289C] | (aica_model.reg[0x289D] << 8)),
                    (unsigned)(aica_model.reg[0x28A0] | (aica_model.reg[0x28A1] << 8)),
                    (unsigned)(aica_ram[0x40] | (aica_ram[0x41] << 8) |
                               (aica_ram[0x42] << 16) | (aica_ram[0x43] << 24)),
                    (unsigned)(aica_ram[0x44] | (aica_ram[0x45] << 8) |
                               (aica_ram[0x46] << 16) | (aica_ram[0x47] << 24)),
                    (unsigned)(aica_ram[0x400] | (aica_ram[0x401] << 8) |
                               (aica_ram[0x402] << 16) | (aica_ram[0x403] << 24)),
                    (unsigned)(aica_ram[0x404] | (aica_ram[0x405] << 8) |
                               (aica_ram[0x406] << 16) | (aica_ram[0x407] << 24)),
                    (unsigned)(aica_ram[0x408] | (aica_ram[0x409] << 8) |
                               (aica_ram[0x40a] << 16) | (aica_ram[0x40b] << 24)),
                    (unsigned)(aica_ram[0x40c] | (aica_ram[0x40d] << 8) |
                               (aica_ram[0x40e] << 16) | (aica_ram[0x40f] << 24)));
            {
                unsigned op;
                fprintf(stderr, "aica cmd:");
                for (op = 0; op < 256u; ++op)
                    if (aica_cmd_hist[op])
                        fprintf(stderr, " %02x:%u", op, aica_cmd_hist[op]);
                fprintf(stderr, " | sound ram above 0x2000: %llu writes, "
                        "%llu bytes, peak %d\n",
                        (unsigned long long)aica_ram_hi_writes,
                        (unsigned long long)aica_ram_hi_bytes, peak);
                peak = 0;
            }
            if (getenv("VF3_ARMHIST")) {
                fprintf(stderr, "arm pc histogram:\n");
                vf3_arm7_pc_hist_dump(40);
            }
            if (getenv("VF3_CTXLOG")) {
                /* the 8 context slots at 0xc300 and the 16 stream records at
                 * 0xcc50: what the A9/AB track walker and the sequencer see */
                unsigned s;
                fprintf(stderr, "aica ctx:");
                for (s = 0; s < 8u; ++s) {
                    uint32_t p = (uint32_t)(aica_ram[0xc300 + 0x20u*s] |
                        (aica_ram[0xc300 + 0x20u*s + 1] << 8) |
                        (aica_ram[0xc300 + 0x20u*s + 2] << 16) |
                        (aica_ram[0xc300 + 0x20u*s + 3] << 24));
                    fprintf(stderr, " %02x:%08x", 0xc300 + 0x20u*s, p);
                }
                fprintf(stderr, "\naica stm:");
                for (s = 0; s < 16u; ++s) {
                    uint32_t b0 = aica_ram[0xcc50 + 0x30u*s];
                    fprintf(stderr, " %02x=%02x", s, b0);
                }
                /* locate the loaded sound data: report every package base
                 * (each package opens with the "DTPK" magic 0x4454504B) and
                 * the first nonzero 4-aligned words of the whole high region
                 * (the reference used 0x86e50; the port may differ). */
                {
                    uint32_t a, shown = 0;
                    unsigned long long first = (unsigned long long)-1;
                    fprintf(stderr, " aica dtpk:");
                    for (a = 0x10000u; a < 0x1F0000u - 4u; a += 4u) {
                        if (aica_ram[a] == 0x44 && aica_ram[a + 1] == 0x54 &&
                            aica_ram[a + 2] == 0x50 && aica_ram[a + 3] == 0x4B)
                            fprintf(stderr, " %x", a);
                    }
                    /* the committed song-data targets (stream record 0xcc50's
                     * fields at +0xc/+0x10 point here, ~0x885d8): is the low
                     * region (the sequencer's note data) populated? */
                    {
                        uint32_t b;
                        fprintf(stderr, "\n aica song:");
                        for (b = 0x885c0u; b < 0x88620u; b += 8u)
                            fprintf(stderr, " %05x=%08x%08x", b,
                                (uint32_t)(aica_ram[b] | (aica_ram[b + 1] << 8) |
                                    (aica_ram[b + 2] << 16) | (aica_ram[b + 3] << 24)),
                                (uint32_t)(aica_ram[b + 4] | (aica_ram[b + 5] << 8) |
                                    (aica_ram[b + 6] << 16) | (aica_ram[b + 7] << 24)));
                        /* the sequencer's voice FIFO at 0xa400: in the
                         * reference this is filled with note words (0x034f01b6
                         * ...) that the voice hardware consumes. */
                        fprintf(stderr, "\n aica fifo:");
                        for (b = 0xa400u; b < 0xa440u; b += 4u)
                            fprintf(stderr, " %05x=%08x", b,
                                (uint32_t)(aica_ram[b] | (aica_ram[b + 1] << 8) |
                                    (aica_ram[b + 2] << 16) | (aica_ram[b + 3] << 24)));
                    }
                    fprintf(stderr, " | obj:");
                    for (a = 0x10000u; a < 0x1F0000u && shown < 24u; a += 4u) {
                        uint32_t w = (uint32_t)(aica_ram[a] |
                            (aica_ram[a + 1] << 8) | (aica_ram[a + 2] << 16) |
                            (aica_ram[a + 3] << 24));
                        if (w == 0) continue;
                        if (first == (unsigned long long)-1) first = a;
                        fprintf(stderr, " %05x=%08x", a, w);
                        ++shown;
                    }
                    fprintf(stderr, " (first %05llx)\n", (unsigned long long)first);
                }
            }
        }
    }
    for (i = 0; i < frames; ++i) {
        int16_t right = 0, left = 0;
        if (aica_replay_writes) {
            /* the reference's own ARM7 writes, replayed one tick at a time
             * through the host's mixer (the fixture's width model: kind 0 is
             * a register-file write, anything else a wide sound-RAM write) */
            while (aica_replay_index < aica_replay_count &&
                   aica_rep_r32(aica_replay_writes + (size_t)aica_replay_index * 20u) == i) {
                const uint8_t *w = aica_replay_writes + (size_t)aica_replay_index * 20u;
                const uint32_t kind = aica_rep_r32(w + 4);
                const uint32_t at = aica_rep_r32(w + 8);
                const uint32_t value = aica_rep_r32(w + 12);
                const uint32_t size = aica_rep_r32(w + 16);
                unsigned b;
                if (kind == 0) {
                    vf3_aica_mixer_write(&aica_mixer, at, value, size);
                } else {
                    const uint32_t aligned = at & ~(size - 1u);
                    for (b = 0; b < size; ++b)
                        if (aligned + b < VF3_AICA_RAM_SIZE)
                            aica_ram[aligned + b] = (uint8_t)(value >> (8u * b));
                }
                ++aica_replay_index;
            }
            vf3_aica_mixer_sample(&aica_mixer, &right, &left);
        } else {
            /* One sample of the chip: 512 ARM7 cycles, the timers, the interrupt
             * update and one stereo frame from the mixer. */
            vf3_aica_arm_sample(&aica_arm, &right, &left);
        }
        dst[2 * i + 0] = left;
        dst[2 * i + 1] = right;
        if (left < 0 ? -left > peak : left > peak) peak = left < 0 ? -left : left;
        if (right < 0 ? -right > peak : right > peak) peak = right < 0 ? -right : right;
    }
}

/* How many channels the driver has keyed: a mixer that answers zero here has
 * nothing to play yet (the register file was never programmed). */
unsigned vf3_native_aica_keyed(void)
{
    unsigned slot, n = 0;
    aica_ensure();
    for (slot = 0; slot < VF3_AICA_SLOT_COUNT; ++slot) n += aica_model.keyed[slot] ? 1u : 0u;
    return n;
}

/* Live-ARM7 execution stats, for the runtime diagnostic 
 * (tests/aica_live_replay.c): whether the interpreter is actually running,
 * how many instructions/cycles it retired, whether it halted, and how many
 * channel-slot (voice) writes it made. */
void vf3_native_aica_arm_stats(unsigned *instructions, uint64_t *cycles,
                               unsigned *halted, unsigned *channel_writes,
                               unsigned *reg_writes, uint32_t *last_pc,
                               unsigned *fiq_count)
{
    aica_ensure();
    if (instructions)  *instructions  = (unsigned)aica_arm.cpu.instructions;
    if (cycles)        *cycles        = aica_arm.cpu.cycles;
    if (halted)        *halted        = aica_arm.cpu.halted;
    if (channel_writes)*channel_writes = (unsigned)aica_arm.channel_writes;
    if (reg_writes)    *reg_writes    = (unsigned)aica_arm.reg_writes;
    if (last_pc)       *last_pc       = aica_arm.cpu.last_pc;
    if (fiq_count)     *fiq_count     = aica_arm.fiq_count;
}

/* The register file, for tests and for a save state. */
const vf3_aica_model *vf3_native_aica_model(void) { aica_ensure(); return &aica_model; }
uint32_t vf3_native_asic_pending(void) { return machine.asic_irq.pending; }
uint32_t vf3_native_asic_iml2(void) { return machine.asic_irq.level2_mask; }
void vf3_native_asic_snapshot(vf3_asic_irq *out) { if (out) *out = machine.asic_irq; }
unsigned vf3_native_take_render(void) { const unsigned n = machine.render_started; machine.render_started = 0; return n; }
uint32_t vf3_native_current_pc(void)
{
    /* a readable port does not write the guest PC while it runs: the entry of
     * the port that is running right now names it */
    if (machine.readable_entry) return machine.readable_entry;
    return machine.cur ? machine.cur->pc : 0u;
}
uint32_t vf3_native_current_budget(void)
{
    return machine.cur ? machine.cur->budget : UINT32_MAX;
}
unsigned vf3_native_take_maple(uint32_t *list) { const unsigned n = machine.maple_started; machine.maple_started = 0; if (list) *list = machine.maple_list; return n; }
void vf3_native_set_maple_buttons(uint16_t buttons) { machine.maple_buttons = buttons; }
void vf3_native_set_maple_pad(const vf3_maple_pad *pad)
{
    if (!pad) return;
    machine.maple_buttons = pad->buttons;
    machine.maple_rtrig = pad->rtrig;
    machine.maple_ltrig = pad->ltrig;
    machine.maple_joyx = pad->joyx;
    machine.maple_joyy = pad->joyy;
    machine.maple_joy2x = pad->joy2x;
    machine.maple_joy2y = pad->joy2y;
}
unsigned vf3_native_take_dma2(void) { const unsigned n = machine.dma2_started; machine.dma2_started = 0; return n; }
static uint32_t (*budget_hook)(vf3_matrix_state *s);
void vf3_native_set_budget_hook(uint32_t (*hook)(vf3_matrix_state *s)) { budget_hook = hook; }

void vf3_native_attach_gdrom(vf3_gdrom *gd)
{
    machine.gd = gd;
    if (gd) { gd->write = gd_write; gd->write_ctx = NULL; }
    /* a drive with a disc in it is ready: its status register reports DRDY
     * and its unit status is "standby" (the reference emulator's
     * gd_setdisc). */
    machine.gd_status = GD_STATUS_DRDY;
    machine.gd_unit_status = GD_UNIT_STANDBY;
}

static void (*poll_hook)(void *);
static void *poll_ctx;
static unsigned run_depth;

void vf3_native_set_poll_hook(void (*hook)(void *), void *ctx) { poll_hook = hook; poll_ctx = ctx; }

/* The BIOS GD-ROM service, served from the attached drive.
 *
 * The loader reaches the drive through the REIOS syscall vector (0x8C001006).
 * Two doors lead there: the matrix chain's REIOS stub, which owns the entry
 * (src/fight/vf3_aica_stub_adapter.c), and the unowned hook, which catches
 * what no module claims.  Both come through here, so the two doors cannot
 * answer the same call differently.
 *
 * The SDL host advances the drive on the frame-event clock. Offline callers
 * can drive transfers by polling (see sys/bios_syscall.h).
 */
int vf3_native_gd_syscall(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram)
{
    if (!machine.gd || (entry & 0x0FFFFFFFu) != VF3_BIOS_SYSCALL_VECTOR) return 0;
    const vf3_guest_mem gm = { (void *)ram, gd_mem_read, gd_mem_write };
    const uint32_t args[8] = { 0, 0, 0, 0, s->v[4], s->v[5], s->v[6], s->v[7] };
    const char *gd_trace = getenv("VF3_GDTRACE");
    const int trace_dma = gd_trace && !strcmp(gd_trace, "dma");
    const int arming = trace_dma && args[7] == VF3_GD_EXEC_SERVER &&
        machine.gd->st.status == VF3_GDC_BUSY && machine.gd->st.command == VF3_GDCC_DMAREAD &&
        !machine.gd->st.multi_read_count;
    uint32_t r0 = 0;
    /* the sector copy lands in the RAM window of this call */
    const vf3_ram_map *saved_map = gd_map;
    gd_map = ram;
    /* VF3_GD_NOCLOCK=1: a poll never advances the drive (isolates timing-dependent differences) */
    const int served = getenv("VF3_GD_NOCLOCK") ? vf3_bios_gd_syscall(machine.gd, &gm, args, &r0)
                                                 : vf3_bios_gd_syscall_clocked(machine.gd, &gm, args, &r0);
    gd_map = saved_map;
    if (!served) return 0;
    if (arming && machine.gd->st.multi_read_count) {
        fprintf(stderr, "[vf3gd] DMA cycle %llu fad %06x count %u dest %08x\n",
                (unsigned long long)machine.gd->clock_cycles, machine.gd->st.multi_read_sector,
                machine.gd->st.multi_read_count, machine.gd->st.multi_read_offset);
    } else if (gd_trace && !trace_dma) {
        fprintf(stderr, "gdsys r7 %u r4 %08x r5 %08x -> r0 %08x st %d left %u pr %08x\n",
                args[7], args[4], args[5], r0, machine.gd->st.status, machine.gd->st.multi_read_count, s->v[16]);
        if (args[7] == VF3_GD_REQ_CMD)
            fprintf(stderr, "  req cmd %u params %08x %08x %08x %08x\n", args[4],
                    vf3_matrix_read(ram, args[5], 4), vf3_matrix_read(ram, args[5] + 4, 4),
                    vf3_matrix_read(ram, args[5] + 8, 4), vf3_matrix_read(ram, args[5] + 12, 4));
    }
    ++machine.bios_calls;
    /* the commands that leave r0 alone must not have it overwritten */
    if (vf3_bios_gd_r0_answered(s->v[7])) s->v[0] = r0;
    s->pc = s->v[16];
    if (poll_hook) poll_hook(poll_ctx);   /* time passes inside the poll: an interrupt may land here */
    return 1;
}

static int unowned_hook(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int *handled)
{
    if (vf3_native_gd_syscall(entry, s, ram)) { *handled = 1; return 1; }
    if (entry == (GUEST_RETURN_SENTINEL & 0x1FFFFFFFu)) {
        /* a module handed the run's return address back as a call (the 29-bit mask hides the 0xDEAD0000 form): the
         * run is over, exactly as when the dispatcher meets it as a plain jump */
        s->pc = GUEST_RETURN_SENTINEL;
        *handled = 1;
        return 1;
    }
    if (getenv("VF3_UNOWNED")) fprintf(stderr, "unowned entry %08x pr %08x r11 %08x r15 %08x\n", entry, s->v[16], s->v[11], s->v[15]);
    if (!machine.unowned_calls++) machine.first_unowned = entry;
    *handled = 0;
    return 0;
}

void vf3_native_bus_map(vf3_ram_map *map, vf3_ram_win *window, uint8_t *ram)
{
    window->data = ram;
    window->base = VF3_NATIVE_RAM_BASE;
    window->len = ram ? VF3_NATIVE_RAM_LEN : 0u;
    map->wins = window;
    map->n = 1;
    map->oob = 0;
    map->device_read = device_read;
    map->device_write = device_write;
    map->device_context = NULL;
}

int vf3_native_tick_run(uint8_t *ram, const uint32_t regs[37], uint32_t entry, uint32_t gbr,
                        vf3_native_tick_result *out)
{
    vf3_ram_win window = { ram, VF3_NATIVE_RAM_BASE, VF3_NATIVE_RAM_LEN };
    vf3_ram_map map = { &window, 1, 0, device_read, device_write, NULL };
    vf3_matrix_state st;
    /* a nested run (an interrupt taken inside a poll) leaves the interrupted run's machine as it found it */
    const int nested = run_depth > 0;
    const typeof(machine) saved = machine;
    uint32_t saved_xf[16];
    memcpy(saved_xf, snapshot_xf, sizeof saved_xf);
    ++run_depth;

    machine.reads = machine.writes = machine.readable_calls = machine.unowned_calls = 0;
    machine.native_display_calls = 0;
    machine.first_unowned = 0;
    machine.bios_calls = 0;
    machine.ram = ram;
    /* the buffer itself is reused between runs; a nested run (an interrupt
     * taken inside a slice) appends to the outer run's words, because the
     * commands it emits belong to the same frame */
    if (!nested) machine.ta_len = 0;
    memset(&st, 0, sizeof st);
    machine.cur = &st;
    /* A nested run (an interrupt handler) has no budget hook, so its budget is
     * its only end: without a cap a handler that waits for something that
     * never comes spins for ever and the port hangs without a word.  The cap
     * turns that into a report: the handler's failed PC says where it was. */
    const unsigned budget = !nested && saved.budget ? saved.budget
                             : (nested ? VF3_NATIVE_NESTED_BUDGET : BLOCK_BUDGET);
    st.budget = budget;
    memcpy(st.v, regs, 37 * sizeof regs[0]);
    memcpy(st.v + 37, snapshot_xf, sizeof snapshot_xf);
    st.v[16] = machine.stop_pc ? machine.stop_pc : GUEST_RETURN_SENTINEL;
    st.gbr = gbr;
    st.gbr_known = 1;
    st.bank_known = 1;                 /* the banked file is written before it is read */

    vf3_family_override = readable_hook;
    vf3_family_missing = unowned_hook;
    vf3_family_fail = NULL;
    vf3_family_enter = getenv("VF3_TRACE_ENTRIES") ? trace_enter : NULL;
    vf3_family_leave = getenv("VF3_TRACE_ENTRIES") ? trace_leave : NULL;
    vf3_family_tail_enter = getenv("VF3_TRACE_ENTRIES") ? trace_tail : NULL;
    vf3_family_call_entry = call_target;
    vf3_family_complete_calls = 1;
    vf3_family_extra_stop = machine.extra_stop;
    vf3_family_tail_retry = 1;
    vf3_ta_flush_hook = ta_flush;
    vf3_family_budget_hook = !nested && saved.budget ? budget_hook : NULL;   /* an interrupt taken inside a slice is not sliced */
    vf3_sq_model = 1;

    const int ok = vf3_matrix_family(entry, &st, &map);

    memset(out, 0, sizeof *out);
    out->ok = ok;
    out->pc = st.pc;
    out->failed_pc = st.failed_pc;
    out->steps_budget_used = budget - st.budget;
    out->budget_left = st.budget;
    out->readable_calls = machine.readable_calls;
    out->native_display_calls = machine.native_display_calls;
    out->unowned_calls = machine.unowned_calls;
    out->first_unowned = machine.first_unowned;
    out->bios_calls = machine.bios_calls;
    out->device_reads = machine.reads;
    out->device_writes = machine.writes;
    out->ta_words = (unsigned)machine.ta_len;
    out->render_starts = machine.render_starts_total;
    out->oob = map.oob;
    out->ta = machine.ta;
    memcpy(out->regs, st.v, sizeof out->regs);
    --run_depth;
    if (!nested) machine.cur = NULL;
    if (nested) {
        uint32_t *ta = machine.ta;
        size_t ta_cap = machine.ta_cap;
        /* the nested run appended its display commands to the outer run's */
        size_t ta_len = machine.ta_len;
        /* the device state is the machine's, not the run's: what an interrupt handler did to it (a Maple or DMA start, the
         * ASIC's pending bits) must survive the handler's return */
        const typeof(machine) inner = machine;
        machine = saved;
        machine.asic_irq = inner.asic_irq;
        machine.render_started = inner.render_started;
        machine.render_starts_total = inner.render_starts_total;
        machine.maple_list = inner.maple_list;
        machine.maple_started = inner.maple_started;
        machine.maple_mdst = inner.maple_mdst;
        machine.dma2_started = inner.dma2_started;
        machine.dmac_sar2 = inner.dmac_sar2; machine.dmac_dar2 = inner.dmac_dar2;
        machine.dmac_dmatcr2 = inner.dmac_dmatcr2; machine.dmac_chcr2 = inner.dmac_chcr2;
        machine.sb_c2dstat = inner.sb_c2dstat; machine.sb_c2dlen = inner.sb_c2dlen;
        machine.ta = ta;
        machine.ta_cap = ta_cap;
        machine.ta_len = ta_len;
        memcpy(snapshot_xf, saved_xf, sizeof saved_xf);
        vf3_family_budget_hook = run_depth == 1 && machine.budget ? budget_hook : NULL;
    }
    return ok;
}

unsigned vf3_native_take_ta(const uint32_t **words)
{
    const unsigned n = (unsigned)machine.ta_len;
    *words = machine.ta;
    machine.ta_len = 0;
    return n;
}

/* ---------------------------------------------------------------- the recorded exit */

/* Skips or loads one window list: <count>, then per window <base> <len> and len/4 word records. */
static int read_windows(FILE *f, uint8_t **ram)
{
    uint64_t v, windows;
    if (!read_rec(f, &windows)) return 0;
    for (uint32_t w = 0; w < (uint32_t)windows; ++w) {
        uint64_t base, len;
        if (!read_rec(f, &base) || !read_rec(f, &len)) return 0;
        const int is_ram = ram && (uint32_t)base == VF3_NATIVE_RAM_BASE && (uint32_t)len == VF3_NATIVE_RAM_LEN;
        if (is_ram && !*ram) *ram = malloc(VF3_NATIVE_RAM_LEN);
        for (uint32_t i = 0; i < (uint32_t)len / 4; ++i) {
            if (!read_rec(f, &v)) return 0;
            if (is_ram && *ram) {
                const uint32_t word = (uint32_t)v;
                memcpy(*ram + 4 * i, &word, 4);
            }
        }
    }
    return 1;
}

int vf3_native_load_exit(const char *path, unsigned pair, uint32_t regs[37], uint8_t **ram)
{
    return load_pair(path, pair, 1, regs, ram);
}

/* Walks the recording structurally (marker, then exactly its payload), so RAM words that happen to look like a marker are never
 * mistaken for one: per pair entry regs (0xFA30) [+ XF bank 0xFA70] + entry windows (0xFA50), exit regs (0xFA32) + exit windows (0xFA60). */
static int load_pair(const char *path, unsigned pair, int want_exit, uint32_t regs[37], uint8_t **ram)
{
    FILE *f = fopen(path, "rb");
    uint64_t v;
    unsigned seen = 0;
    int stage = 0; /* 0 entry regs, 1 entry windows, 2 exit regs, 3 exit windows */
    *ram = NULL;
    memset(snapshot_xf, 0, sizeof snapshot_xf);
    if (!f) return 0;
    while (read_rec(f, &v)) {
        const uint32_t marker = (uint32_t)(v & 0xFFFFu);
        if ((v >> 16) == 0 || marker < 0xFA30) continue;
        const int mine = seen == pair;
        if (marker == 0xFA30 && stage == 0) {
            for (int i = 0; i < 37; ++i) {
                if (!read_rec(f, &v)) goto fail;
                if (mine && !want_exit) regs[i] = (uint32_t)v;
            }
            stage = 1;
        } else if (marker == 0xFA70 && stage == 1) {
            for (int i = 0; i < 16; ++i) {
                if (!read_rec(f, &v)) goto fail;
                if (mine && !want_exit) snapshot_xf[i] = (uint32_t)(v >> 16);
            }
        } else if (marker == 0xFA50 && stage == 1) {
            if (!read_windows(f, mine && !want_exit ? ram : NULL)) goto fail;
            if (mine && !want_exit) { fclose(f); return *ram != NULL; }
            stage = 2;
        } else if (marker == 0xFA32 && stage == 2) {
            for (int i = 0; i < 37; ++i) {
                if (!read_rec(f, &v)) goto fail;
                if (mine && want_exit) regs[i] = (uint32_t)v;
            }
            stage = 3;
        } else if (marker == 0xFA60 && stage == 3) {
            if (!read_windows(f, mine && want_exit ? ram : NULL)) goto fail;
            if (mine && want_exit) { fclose(f); return *ram != NULL; }
            ++seen;
            stage = 0;
        }
    }
fail:
    fclose(f);
    free(*ram);
    *ram = NULL;
    return 0;
}
