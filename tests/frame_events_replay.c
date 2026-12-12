#include <stdio.h>

#include "fight/native_tick.h"
#include "sys/frame_events.h"

static int check_render(unsigned words, uint32_t delay)
{
    enum { RENDER_DONE = 4 };
    const uint32_t regs[37] = {0};
    vf3_frame_events events;
    vf3_frame_events_init(&events, NULL, 0, NULL, NULL);
    events.cyc_per_insn = 1u << 16;
    vf3_frame_events_start_render(&events, 20, words);

    vf3_frame_events_slice(&events, 20 + delay - 1, regs);
    if (vf3_native_asic_pending() & RENDER_DONE) {
        fprintf(stderr, "render IRQ arrived before its deadline for %u words\n", words);
        return 1;
    }
    vf3_frame_events_slice(&events, 1, regs);
    if (!(vf3_native_asic_pending() & RENDER_DONE) || events.render_due) {
        fprintf(stderr, "render IRQ missing at its deadline for %u words\n", words);
        return 1;
    }

    vf3_ram_map map;
    vf3_ram_win window;
    vf3_native_bus_map(&map, &window, NULL);
    map.device_write(map.device_context, 0x005f6900u, 4, RENDER_DONE);
    vf3_frame_events_slice(&events, 1, regs);
    if (vf3_native_asic_pending() & RENDER_DONE) {
        fprintf(stderr, "render IRQ asserted again for %u words\n", words);
        return 1;
    }
    return 0;
}

int main(void)
{
    if (check_render(0, 4096) || check_render(88, 485200) ||
        check_render(186904, 1500000))
        return 1;
    puts("render IRQ deadlines: ok");
    return 0;
}
