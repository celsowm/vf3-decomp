/* arcade.c - the retail Normal Mode ladder.  See arcade.h. */
#include "arcade.h"

uint32_t vf3_arcade_random(uint32_t *seed)
{
    *seed = *seed * UINT32_C(0x5D588B65) + 1u;
    return (*seed >> 16) & 0x7FFFu;
}

void vf3_arcade_ladder(uint32_t *seed, uint8_t ladder[VF3_ARCADE_FIGHTS])
{
    /* Every fighter but Dural, shuffled by 32 swaps.  The retail list has
     * twelve places; the ninth is then overwritten with Dural, so the last
     * four fighters of the shuffle are not met. */
    uint8_t list[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12};
    for (unsigned swap = 0; swap < 32u; ++swap) {
        const uint32_t r = vf3_arcade_random(seed);
        const unsigned i = (r & 0xFFu) % 12u, j = ((r >> 8) & 0xFFu) % 12u;
        const uint8_t a = list[i];
        list[i] = list[j];
        list[j] = a;
    }
    for (unsigned n = 0; n + 1u < VF3_ARCADE_FIGHTS; ++n)
        ladder[n] = list[n];
    ladder[VF3_ARCADE_FIGHTS - 1] = VF3_ARCADE_DURAL;
}

uint8_t vf3_arcade_costume(uint8_t player_costume, uint8_t kind)
{
    return (uint8_t)(player_costume < 13u ? kind + 13u : kind);
}

uint8_t vf3_arcade_stage(uint8_t kind)
{
    static const uint8_t home[13] = {0x0E, 0x07, 0x02, 0x05, 0x0C, 0x01, 0x09,
                                     0x0D, 0x0B, 0, 0x08, 0x06, 0x0F};
    return kind < 13u ? home[kind] : 0;
}

uint32_t vf3_arcade_draw(uint32_t *seed)
{
    *seed = *seed * UINT32_C(69069) + 1u;
    return (*seed >> 16) & 0x7FFFu;
}

uint8_t vf3_arcade_dural_stage(const uint8_t *image, size_t size,
                               uint8_t player_costume, uint32_t *seed)
{
    const size_t pointer = 0x100AFCu + 4u * (size_t)player_costume;
    if (!image || player_costume >= 26u || pointer + 4u > size)
        return 0;
    const uint32_t address = (uint32_t)image[pointer] | (uint32_t)image[pointer + 1u] << 8 |
                             (uint32_t)image[pointer + 2u] << 16 |
                             (uint32_t)image[pointer + 3u] << 24;
    const size_t table = (size_t)((address & 0x1FFFFFFFu) - 0x0C010000u);
    if ((address & 0x1FFFFFFFu) < 0x0C010000u || table + 16u > size)
        return 0;
    return image[table + (vf3_arcade_draw(seed) & 15u)];
}

void vf3_arcade_run_start(vf3_arcade_run *run, uint32_t seed)
{
    *run = (vf3_arcade_run){.screen = VF3_ARCADE_FIGHTING, .fight = 1};
    vf3_arcade_ladder(&seed, run->ladder);
}

static void show(vf3_arcade_run *run, vf3_arcade_screen screen)
{
    run->screen = screen;
    run->ticks = 0;
}

vf3_arcade_action vf3_arcade_run_step(vf3_arcade_run *run, bool match_over, bool won,
                                      bool confirm)
{
    if (run->screen == VF3_ARCADE_OFF)
        return VF3_ARCADE_NOTHING;
    if (run->screen == VF3_ARCADE_FIGHTING) {
        if (match_over) {
            run->won = won;
            show(run, run->fight == VF3_ARCADE_FIGHTS ? VF3_ARCADE_ENDED :
                      won ? VF3_ARCADE_WON : VF3_ARCADE_CONTINUE);
        }
        return VF3_ARCADE_NOTHING;
    }
    ++run->ticks;
    confirm = confirm && run->ticks >= VF3_ARCADE_CONFIRM_TICKS;
    if (run->screen == VF3_ARCADE_WON) {
        if (!confirm && run->ticks < VF3_ARCADE_WON_TICKS)
            return VF3_ARCADE_NOTHING;
        ++run->fight;
        show(run, VF3_ARCADE_FIGHTING);
        return VF3_ARCADE_LOAD_FIGHT;
    }
    if (run->screen == VF3_ARCADE_CONTINUE) {
        if (confirm) {
            show(run, VF3_ARCADE_FIGHTING);
            return VF3_ARCADE_LOAD_FIGHT;
        }
        if (run->ticks >= VF3_ARCADE_CONFIRM_TICKS + VF3_ARCADE_CONTINUE_SECONDS * 60u)
            show(run, VF3_ARCADE_GAME_OVER);
        return VF3_ARCADE_NOTHING;
    }
    if (!confirm && run->ticks < VF3_ARCADE_END_TICKS)
        return VF3_ARCADE_NOTHING;
    show(run, VF3_ARCADE_OFF);
    return VF3_ARCADE_LEAVE;
}

unsigned vf3_arcade_continue_count(const vf3_arcade_run *run)
{
    const unsigned end = VF3_ARCADE_CONFIRM_TICKS + VF3_ARCADE_CONTINUE_SECONDS * 60u;
    /* 9 to 0, as the game's 0x27F counted down in 64ths. */
    if (run->ticks <= VF3_ARCADE_CONFIRM_TICKS)
        return VF3_ARCADE_CONTINUE_SECONDS - 1u;
    return run->ticks >= end ? 0 : (end - run->ticks - 1u) / 60u;
}
