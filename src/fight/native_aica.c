/* The AICA side of the native tick: the register file, the sound RAM, the
 * ARM7 that runs the game's firmware and the stereo mixer the host feeds
 * its stream and its --wav-out tape from.  The machine around the run is
 * native_tick.c. */
#include "fight/native_tick_internal.h"

/* sound RAM (0x00800000): the loader reads the driver-published free size at 0x88. Kept outside `machine`, which nested runs copy */
uint8_t aica_ram[AICA_RAM_LEN];

/* The AICA itself: its register file (0x00700000 on the SH-4's side), the
 * mixer over the sound RAM above, and the ARM7 that runs the game's sound
 * firmware.  The guest uploads SNDDRV.BIN into the sound RAM and releases the
 * ARM7 through ARMRST; the firmware publishes "INIT" at sound RAM +0x5C (the
 * word the loader polls), programs the channel slots through the register
 * file's ARM window, and services the SH-4's command ring.  The model is
 * built on first use so a tick that never touches the sound chip pays
 * nothing. */
vf3_aica_model aica_model;
static vf3_aica_mixer aica_mixer;
vf3_aica_arm aica_arm;
int aica_up;
/* What the guest put into the driver's command ring (0x400..0x4FF) and how
 * much of the sound RAM above the driver's own area it filled.  The kit the
 * music driver plays lives at 0x86E54 and up (docs/re/sound_bgm.md), so a
 * write above 0x2000 is the game loading a voice set. */
uint32_t aica_cmd_hist[256];
uint64_t aica_ram_hi_writes, aica_ram_hi_bytes;
void aica_ensure(void)
{
    if (aica_up) return;
    vf3_aica_init(&aica_model, aica_ram);
    vf3_aica_mixer_init(&aica_mixer, &aica_model);
    vf3_aica_arm_init(&aica_arm, &aica_model, &aica_mixer);
    aica_up = 1;
}
int aica_register(uint32_t physical) { return physical >= 0x00700000u && physical < 0x00708000u; }
/* Polls spent on the driver's mailbox (the protocol is described next to the
 * AICA_MBOX_* macros in native_tick_internal.h). */
unsigned aica_mbox_polls;
/* The upload engine's length and the polls left before it completes (the
 * AICA_UPLOAD_* macros). */
uint32_t aica_upload_len;
uint64_t aica_upload_polls_left;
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
int aica_real_io(void)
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
uint32_t aica_armrst;           /* the register as the guest left it */
int aica_log_on(void) { return getenv("VF3_AICALOG") != NULL; }
void (*aica_sync)(uint32_t budget_left);
void vf3_native_aica_set_sync(void (*sync)(uint32_t budget_left)) { aica_sync = sync; }
void aica_sync_bus(uint32_t address)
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
void aica_arm_boot(void)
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
