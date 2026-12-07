/* The RAM executor's bus over the port's guest memory (src/sys/guest_bus.c).
 *
 * Checks the decode the interpreter gets: RAM at every width, the four RAM
 * mirrors, the device model behind the addresses the RAM does not cover, the
 * store-narrowing rule, the two store queues and their PREF bursts into the
 * TA and VRAM hooks the host sets.  The executor itself (dream-recomp's dev
 * interpreter) is not part of this build; the bus is proved by calling the
 * very callbacks its struct carries.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/family_hooks.h"
#include "fight/native_tick.h"
#include "sys/guest_bus.h"
#include "sys/sh4_irq.h"

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

void vf3_sq_reset(void);
extern uint32_t vf3_ta_flush_dest;

static uint32_t flush_words[8];
static unsigned flush_count;
static uint32_t flush_dest;

static void ta_flush(const uint32_t *words, unsigned n)
{
    flush_count = n;
    flush_dest = vf3_ta_flush_dest;
    for (unsigned i = 0; i < n && i < 8; ++i) flush_words[i] = words[i];
}

static uint32_t vram_dest[16], vram_value[16];
static unsigned vram_count;

static void vram_write(uint32_t dest, uint32_t value)
{
    if (vram_count < 16) { vram_dest[vram_count] = dest; vram_value[vram_count] = value; }
    ++vram_count;
}

int main(void)
{
    uint8_t *ram = calloc(1, VF3_NATIVE_RAM_LEN);
    CHECK(ram != NULL);

    vf3_ram_win window;
    vf3_ram_map map;
    vf3_ram_bus bus;
    vf3_native_bus_map(&map, &window, ram);
    vf3_guest_bus_attach(&bus, &map);
    CHECK(bus.context == &map);
    CHECK(bus.read == vf3_guest_bus_read && bus.write == vf3_guest_bus_write);
    CHECK(bus.sq_write == vf3_guest_bus_sq_write && bus.sq_flush == vf3_guest_bus_sq_flush);

    uint64_t v = 0;
    /* RAM, every width, little endian and without touching the neighbours. */
    CHECK(bus.write(bus.context, 0x0C001234u, 1, 0x5Au));
    CHECK(bus.read(bus.context, 0x0C001234u, 1, &v) && v == 0x5Au);
    CHECK(ram[0x1234] == 0x5A && ram[0x1233] == 0 && ram[0x1235] == 0);
    CHECK(bus.write(bus.context, 0x0C001236u, 2, 0xBEEFu));
    CHECK(bus.read(bus.context, 0x0C001236u, 2, &v) && v == 0xBEEFu);
    CHECK(bus.read(bus.context, 0x0C001234u, 4, &v) && v == 0xBEEF005Au);
    CHECK(bus.write(bus.context, 0x0C002000u, 4, 0x11223344u));
    CHECK(bus.read(bus.context, 0x0C002000u, 4, &v) && v == 0x11223344u);
    CHECK(bus.write(bus.context, 0x0C002008u, 8, 0x1122334455667788ull));
    CHECK(bus.read(bus.context, 0x0C002008u, 8, &v) && v == 0x1122334455667788ull);
    CHECK(bus.read(bus.context, 0x0C002008u, 4, &v) && v == 0x55667788u);
    CHECK(bus.read(bus.context, 0x0C00200Cu, 4, &v) && v == 0x11223344u);

    /* The RAM mirrors: the same bytes through 0x8c, 0xac and 0x0d..0x0f. */
    CHECK(bus.write(bus.context, 0x8C001000u, 4, 0xA1B2C3D4u));
    CHECK(bus.read(bus.context, 0x0C001000u, 4, &v) && v == 0xA1B2C3D4u);
    CHECK(bus.read(bus.context, 0xAC001000u, 4, &v) && v == 0xA1B2C3D4u);
    CHECK(bus.write(bus.context, 0x0D001004u, 4, 0x01020304u));
    CHECK(bus.read(bus.context, 0x0C001004u, 4, &v) && v == 0x01020304u);

    /* The device model behind the addresses the RAM does not cover: the ASIC's
     * normal-interrupt status is readable and write-one-to-clear, and a byte
     * store is narrowed to its access size before the model sees it. */
    vf3_native_raise_asic(0x00080000u);
    CHECK(bus.read(bus.context, 0x005F6900u, 4, &v) && v == 0x00080000u);
    CHECK(bus.read(bus.context, 0xA05F6900u, 4, &v) && v == 0x00080000u);
    CHECK(bus.write(bus.context, 0x005F6900u, 4, 0x00080000u));
    CHECK(bus.read(bus.context, 0x005F6900u, 4, &v) && v == 0u);
    CHECK(bus.write(bus.context, 0x005F6910u, 1, 0xFFFFFF10u));
    CHECK(bus.read(bus.context, 0x005F6910u, 4, &v) && v == 0x10u);

    /* The SH-4's CCN INTEVT register: an accepted interrupt writes it and the
     * guest's kernel reads it through the same bus, on both mirrors. */
    vf3_sh4_intevt = 0x320u;
    CHECK(bus.read(bus.context, 0x1F000028u, 4, &v) && v == 0x320u);
    CHECK(bus.read(bus.context, 0xFF000028u, 4, &v) && v == 0x320u);
    CHECK(bus.write(bus.context, 0xFF000028u, 4, 0x360u));
    CHECK(bus.read(bus.context, 0x1F000028u, 4, &v) && v == 0x360u);
    vf3_sh4_intevt = 0;

    /* The two store queues and their bursts.  QACR0/1 pick the area; area 4
     * is the Tile Accelerator's polygon stream and area 1 is the VRAM. */
    vf3_sq_reset();
    vf3_sq_model = 1;
    vf3_ta_flush_hook = ta_flush;
    vf3_vram_hook = vram_write;

    CHECK(bus.write(bus.context, 0x1F000038u, 4, 0x10u));   /* QACR0: area 4 */
    CHECK(bus.write(bus.context, 0x1F00003Cu, 4, 0x10u));   /* QACR1: area 4 */
    for (unsigned i = 0; i < 8; ++i)
        CHECK(bus.sq_write(bus.context, 0xE0000000u + 4u * i, 0xDEAD0000u | i));
    for (unsigned i = 0; i < 8; ++i)
        CHECK(bus.sq_write(bus.context, 0xE0000020u + 4u * i, 0xBEEF0000u | i));

    flush_count = 0;
    CHECK(bus.sq_flush(bus.context, 0xE0000000u));
    CHECK(flush_count == 8 && flush_dest == 0x10000000u);
    for (unsigned i = 0; i < 8; ++i) CHECK(flush_words[i] == (0xDEAD0000u | i));

    flush_count = 0;
    CHECK(bus.sq_flush(bus.context, 0xE0000020u));          /* queue 1 */
    CHECK(flush_count == 8 && flush_dest == 0x10000020u);
    for (unsigned i = 0; i < 8; ++i) CHECK(flush_words[i] == (0xBEEF0000u | i));

    CHECK(bus.write(bus.context, 0x1F000038u, 4, 0x04u));   /* QACR0: area 1 */
    CHECK(bus.sq_write(bus.context, 0xE0000000u, 0x12345678u));
    vram_count = 0;
    CHECK(bus.sq_flush(bus.context, 0xE0000000u));
    CHECK(vram_count == 8 && vram_dest[0] == 0x04000000u && vram_value[0] == 0x12345678u);
    CHECK(vram_dest[7] == 0x0400001Cu);

    vf3_ta_flush_hook = NULL;
    vf3_vram_hook = NULL;
    vf3_sq_model = 0;
    vf3_sq_reset();

    /* Only a width the SH-4 does not have is refused. */
    CHECK(!bus.read(bus.context, 0x0C000000u, 3, &v));
    CHECK(!bus.write(bus.context, 0x0C000000u, 0, 0));

    free(ram);
    puts("guest bus over the port's RAM and devices: PASS");
    return 0;
}
