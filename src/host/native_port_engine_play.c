/* The original fight engine as the game (experimental): the translated retail
 * fight tick decides everything from the pad.  It runs on its own thread, so a
 * slow tick and a drawn frame do not add up.  The tick has no round logic: the
 * KO pause, the score, the timer and the restart here are previews. */
#include "native_port_engine_play.h"
#include "native_port_sound.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ENGINE_ROUND_PAUSE = 180, ENGINE_MATCH_PAUSE = 300 };

struct vf3_engine_play {
    vf3_port_engine *game;
    vf3_port_engine_actor actors[2]; /* the caller's copy */
    bool stop_on_failure;
    uint8_t stage;

    SDL_Thread *thread;
    SDL_Semaphore *go, *done;
    /* The thread's from go to done. */
    vf3_port_engine_actor next_actors[2];
    vf3_native_fight next_fight;
    uint32_t input, pressed;
    bool quit, ok, restarted;
    bool sound;
    int16_t next_pcm[VF3_PORT_SOUND_FIELD_FRAMES * 2], pcm[VF3_PORT_SOUND_FIELD_FRAMES * 2];
};

static void engine_new_round(vf3_engine_play *play)
{
    vf3_native_fight *fight = &play->next_fight;
    vf3_port_engine_restart(play->game);
    for (unsigned i = 0; i < 2; ++i)
        vf3_port_engine_read(play->game, i, &play->next_actors[i]);
    fight->player.health = play->next_actors[0].health;
    fight->cpu.health = play->next_actors[1].health;
    fight->phase = VF3_NATIVE_FIGHT;
    fight->phase_frames = 0;
    fight->round_result = VF3_NATIVE_RESULT_NONE;
    fight->timer_frames = fight->round_time_frames;
    fight->round_started = 1;
}

/* One field.  Fails only when stop_on_failure and the tick reached unported
 * code. */
static bool engine_field(vf3_engine_play *play)
{
    vf3_native_fight *fight = &play->next_fight;
    const uint32_t pressed = play->pressed;
    play->restarted = false;
    fight->round_started = 0;
    fight->player_contact = fight->cpu_contact = (vf3_native_contact_event){0};
    if (fight->phase != VF3_NATIVE_FIGHT)
        ++fight->phase_frames;
    /* As the port's own fight: the KO pause leads to the next round or, with
     * the match decided, to the match result, where START starts again. */
    if (fight->phase == VF3_NATIVE_ROUND_END &&
        (fight->player.rounds >= fight->rounds_to_win ||
         fight->cpu.rounds >= fight->rounds_to_win)) {
        fight->phase = VF3_NATIVE_MATCH_END;
        fight->phase_frames = 0;
    }
    const bool new_match = (pressed & VF3_NATIVE_REMATCH) ||
        (fight->phase == VF3_NATIVE_MATCH_END && (pressed & VF3_NATIVE_START));
    if (new_match || (fight->phase == VF3_NATIVE_ROUND_END &&
            ((pressed & VF3_NATIVE_START) || fight->phase_frames >= ENGINE_ROUND_PAUSE))) {
        if (new_match)
            fight->player.rounds = fight->cpu.rounds = 0;
        engine_new_round(play);
        play->restarted = true;
        return true;
    }
    /* After the knockout has played out the match result holds still. */
    if (fight->phase == VF3_NATIVE_MATCH_END && fight->phase_frames >= ENGINE_MATCH_PAUSE)
        return true;
    /* The pad is dead once the round is over. */
    const uint8_t pad = fight->phase == VF3_NATIVE_FIGHT
        ? vf3_port_engine_pad(play->input) : 0;
    if (!vf3_port_engine_step(play->game, pad)) {
        if (play->stop_on_failure)
            return false;
        engine_new_round(play);
        play->restarted = true;
        return true;
    }
    vf3_native_fighter *fighters[2] = {&fight->player, &fight->cpu};
    for (unsigned i = 0; i < 2; ++i) {
        vf3_port_engine_read(play->game, i, &play->next_actors[i]);
        /* A hit sound whenever a fighter loses health (preview). */
        if (play->next_actors[i].health < fighters[i]->health)
            (i ? &fight->player_contact : &fight->cpu_contact)->attack = VF3_NATIVE_ACTION_PUNCH;
        fighters[i]->health = play->next_actors[i].health;
    }
    if (fight->phase != VF3_NATIVE_FIGHT)
        return true;
    if (fight->timer_frames)
        --fight->timer_frames;
    if (!fight->player.health || !fight->cpu.health || !fight->timer_frames) {
        const int lead = fight->player.health - fight->cpu.health;
        fight->phase = VF3_NATIVE_ROUND_END;
        fight->phase_frames = 0;
        fight->round_result = !lead ? VF3_NATIVE_RESULT_DRAW
            : fight->timer_frames ? VF3_NATIVE_RESULT_KNOCKOUT : VF3_NATIVE_RESULT_TIMEOUT;
        if (lead > 0)
            ++fight->player.rounds;
        else if (lead < 0)
            ++fight->cpu.rounds;
    }
    return true;
}

static int SDLCALL engine_thread(void *data)
{
    vf3_engine_play *play = data;
    for (;;) {
        SDL_WaitSemaphore(play->go);
        if (play->quit)
            return 0;
        play->ok = engine_field(play);
        if (play->sound)
            vf3_port_sound_render(play->next_pcm);
        SDL_SignalSemaphore(play->done);
    }
}

vf3_engine_play *vf3_engine_play_open(const char *snapshot, const char *gamedata,
                                      vf3_native_fight *fight,
                                      unsigned fight_number, bool stop_on_failure)
{
    vf3_engine_play *play = calloc(1, sizeof *play);
    if (!play)
        return NULL;
    play->game = vf3_port_engine_load(snapshot);
    if (!play->game) {
        vf3_engine_play_close(play);
        return NULL;
    }
    play->stop_on_failure = stop_on_failure;
    vf3_port_engine_fight_number(play->game, fight_number);
    play->stage = vf3_port_engine_stage(play->game);
    play->next_fight = *fight;
    engine_new_round(play);
    *fight = play->next_fight;
    memcpy(play->actors, play->next_actors, sizeof play->actors);
    play->sound = vf3_port_sound_open(gamedata, play->stage, play->actors[0].kind,
                                      play->actors[1].kind);
    if (play->sound)
        vf3_port_engine_sound_ring(play->game, vf3_port_sound_ring());
    play->go = SDL_CreateSemaphore(0);
    play->done = SDL_CreateSemaphore(0);
    if (play->go && play->done)
        play->thread = SDL_CreateThread(engine_thread, "vf3 engine", play);
    if (!play->thread) {
        fprintf(stderr, "vf3port: cannot start the engine thread: %s\n", SDL_GetError());
        vf3_engine_play_close(play);
        return NULL;
    }
    SDL_SignalSemaphore(play->go); /* the first field, with no input */
    return play;
}

void vf3_engine_play_close(vf3_engine_play *play)
{
    if (!play)
        return;
    if (play->thread) {
        play->quit = true;
        SDL_SignalSemaphore(play->go);
        SDL_WaitThread(play->thread, NULL);
    }
    if (play->go)
        SDL_DestroySemaphore(play->go);
    if (play->done)
        SDL_DestroySemaphore(play->done);
    vf3_port_engine_free(play->game);
    free(play);
}

bool vf3_engine_play_step(vf3_engine_play *play, vf3_native_fight *fight,
                          uint32_t input, uint32_t pressed, bool *restarted)
{
    SDL_WaitSemaphore(play->done);
    if (!play->ok)
        return false;
    *fight = play->next_fight;
    memcpy(play->actors, play->next_actors, sizeof play->actors);
    *restarted = play->restarted;
    memcpy(play->pcm, play->next_pcm, sizeof play->pcm);
    play->input = input;
    play->pressed = pressed;
    SDL_SignalSemaphore(play->go);
    return true;
}

const int16_t *vf3_engine_play_sound(const vf3_engine_play *play)
{
    return play->sound ? play->pcm : NULL;
}

uint8_t vf3_engine_play_stage(const vf3_engine_play *play)
{
    return play->stage;
}

const vf3_port_engine_actor *vf3_engine_play_actors(const vf3_engine_play *play)
{
    return play->actors;
}
