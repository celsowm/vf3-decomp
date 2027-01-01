#include "dtpk_player.h"
#include "dtpk.h"
#include "sys/aica_mixer.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { DTPK_PCM_RATE = 44100, DTPK_TICKS_PER_SECOND = 1000 };

typedef struct {
    const uint8_t *settings;
    uint8_t bank, program, level, bend, modulation;
} TrackChannel;

typedef struct {
    const uint8_t *tone, *group;
    unsigned channel, key;
    int pitch;
} PlayingNote;

struct dtpk_player {
    Dtpk pack;
    DtpkTrackReader first, track;
    TrackChannel channels[16], initial[16];
    PlayingNote notes[VF3_AICA_SLOT_COUNT];
    vf3_aica_model model;
    vf3_aica_mixer mixer;
    uint64_t frame, event_time;
    unsigned next_slot;
    int finished;
    uint8_t ram[VF3_AICA_RAM_SIZE];
};

static unsigned word(const uint8_t *bytes)
{
    return bytes[0] | ((unsigned)bytes[1] << 8);
}

static int signed_byte(unsigned value)
{
    return value < 128u ? (int)value : (int)value - 256;
}

static void write_chip(vf3_aica_mixer *mixer, unsigned slot, unsigned reg, unsigned value)
{
    vf3_aica_mixer_write(mixer, slot * VF3_AICA_SLOT_STRIDE + reg, value, 2);
}

static void write_slot(DtpkPlayer *p, unsigned slot, unsigned reg, unsigned value)
{
    write_chip(&p->mixer, slot, reg, value);
}

static unsigned gain_scale(unsigned gain, unsigned factor)
{
    gain = (gain * (factor * 2u)) >> 8;
    return gain ? gain + 1u : 0;
}

static unsigned note_attenuation(DtpkPlayer *p, const TrackChannel *c,
                                 const DtpkNote *note, uint8_t velocity)
{
    const int response = dtpk_velocity(&p->pack, note->group[6], velocity);
    if (response < 0)
        return 255;
    unsigned level = gain_scale((unsigned)response, note->tone[8] >> 1);
    level = gain_scale(level, c->settings[10]);
    level = gain_scale(level, c->level);
    level = gain_scale(level, 127);
    level = gain_scale(level, 127);
    return level ? (255u - level) >> 1 : 255;
}

static unsigned aica_pitch(int pitch)
{
    /* SNDDRV pitch is in 1/256 semitones. Its FNS table samples the
     * exponential at 768 steps per octave and rounds to nearest. */
    int octave = pitch / 3072;
    int fraction = pitch % 3072;
    if (fraction < 0) {
        --octave;
        fraction += 3072;
    }
    const double exponent = (double)(fraction / 4) / 768.0;
    const unsigned fns = (unsigned)(1024.0 * (exp2(exponent) - 1.0) + 0.5);
    return (((unsigned)octave & 15u) << 11) | fns;
}

static unsigned note_pitch(const TrackChannel *channel, const PlayingNote *note)
{
    const int bend = (int)channel->bend - 64;
    const unsigned range = note->group[bend < 0 ? 0x22 : 0x21];
    return aica_pitch(note->pitch + bend * (int)range * 4);
}

static unsigned note_lfo(const TrackChannel *channel, const PlayingNote *note)
{
    unsigned lfo = word(note->tone + 0x30) & 0x7fffu;
    /* Opening-bank modulation routes of type 15 target pitch LFO depth. */
    if ((note->group[0x10] & 31u) == 15u && note->group[0x11] < 128u) {
        const unsigned depth = ((note->group[0x11] * 7u) >> 7) * channel->modulation >> 7;
        if (depth > ((lfo >> 5) & 7u))
            lfo = (lfo & ~(7u << 5)) | (depth << 5);
    }
    return lfo;
}

typedef struct {
    unsigned address; /* of the waveform in sound RAM */
    unsigned pitch, lfo, dsp, pan, send, attenuation;
} VoiceSettings;

static void start_voice(vf3_aica_mixer *mixer, unsigned slot, const DtpkNote *note,
                        const VoiceSettings *voice)
{
    const uint8_t *tone = note->tone;
    write_chip(mixer, slot, 0x04, voice->address & 0xffffu);
    write_chip(mixer, slot, 0x08, note->wave.loop_start);
    write_chip(mixer, slot, 0x0c, note->wave.end);
    write_chip(mixer, slot, 0x10, word(tone + 0x0c));
    write_chip(mixer, slot, 0x14, word(tone + 0x0e));
    write_chip(mixer, slot, 0x18, voice->pitch);
    write_chip(mixer, slot, 0x1c, voice->lfo);
    write_chip(mixer, slot, 0x20, voice->dsp);
    write_chip(mixer, slot, 0x24, voice->pan | (voice->send << 8));
    unsigned filter = 0x20;
    if (word(tone + 0x10) & 0x7ffu) {
        for (unsigned i = 0; i < 5; ++i)
            write_chip(mixer, slot, 0x2c + 4u * i, (word(tone + 0x10 + 2u * i) & 0x7ffu) << 2);
        write_chip(mixer, slot, 0x40, ((tone[0x11] << 5) | (tone[0x13] >> 3)) & 0x3ffu);
        write_chip(mixer, slot, 0x44, ((tone[0x15] << 5) | (tone[0x17] >> 3)) & 0x3ffu);
        filter = tone[0x19] >> 3;
    }
    write_chip(mixer, slot, 0x28, filter | (voice->attenuation << 8));
    write_chip(mixer, slot, 0, (voice->address >> 16) | ((unsigned)note->wave.format << 7) |
                               ((unsigned)note->wave.loop << 9) | 0xc000u);
}

/* The mixer's voices start with every slot off and the chip at full volume. */
static void reset_chip(vf3_aica_mixer *mixer, vf3_aica_model *model, uint8_t *ram)
{
    vf3_aica_init(model, ram);
    vf3_aica_mixer_init(mixer, model);
    /* Driver reset executes key-off on every slot before the first note. */
    write_chip(mixer, 0, 0, 0x8000u);
    vf3_aica_mixer_write(mixer, 0x2800u, 15u, 2);
}

static void release_note(DtpkPlayer *p, unsigned slot)
{
    write_slot(p, slot, 0, (vf3_aica_read(&p->model, slot * VF3_AICA_SLOT_STRIDE, 2)
                            & 0x3fffu) | 0x8000u);
    p->notes[slot].tone = NULL;
}

static void note_off(DtpkPlayer *p, unsigned channel, unsigned key)
{
    for (unsigned slot = 0; slot < VF3_AICA_SLOT_COUNT; ++slot) {
        const PlayingNote *note = &p->notes[slot];
        if (note->tone && note->channel == channel && note->key == key)
            release_note(p, slot);
    }
}

static unsigned allocate_slot(DtpkPlayer *p)
{
    for (unsigned offset = 0; offset < VF3_AICA_SLOT_COUNT; ++offset) {
        const unsigned slot = (p->next_slot + offset) % VF3_AICA_SLOT_COUNT;
        if (vf3_aica_mixer_channel_state(&p->mixer, slot)->enabled)
            continue;
        p->next_slot = (slot + 1u) % VF3_AICA_SLOT_COUNT;
        return slot;
    }
    const unsigned slot = p->next_slot;
    p->next_slot = (slot + 1u) % VF3_AICA_SLOT_COUNT;
    release_note(p, slot);
    return slot;
}

static void play_note(DtpkPlayer *p, unsigned channel, uint8_t key, uint8_t velocity)
{
    const TrackChannel *c = &p->channels[channel];
    if (!c->settings)
        return;
    for (unsigned layer = 0; layer < 4; ++layer) {
        DtpkNote note;
        if (dtpk_note_get(&p->pack, c->bank, c->program, key, velocity, layer, &note) != 1)
            continue;
        const unsigned slot = allocate_slot(p);
        const uint8_t *tone = note.tone;
        const int pitch = (note.fixed_pitch ? 0 : (int)key - 60) * 256 +
                          signed_byte(tone[10]) * 256 + signed_byte(tone[11]) * 4;
        p->notes[slot] = (PlayingNote){ tone, note.group, channel, key, pitch };
        const VoiceSettings voice = {
            .address = (unsigned)(note.wave.data - p->ram),
            .pitch = note_pitch(c, &p->notes[slot]), .lfo = note_lfo(c, &p->notes[slot]),
            .dsp = tone[0x1e] & 0x80u ? c->settings[8] : tone[0x1f],
            .pan = (tone[6] & 0x80u ? c->settings[11] : tone[6]) & 31u,
            .send = (tone[7] & 0x80u ? c->settings[9] : tone[7]) & 15u,
            .attenuation = note_attenuation(p, c, &note, velocity)
        };
        start_voice(&p->mixer, slot, &note, &voice);
    }
}

static void apply_event(DtpkPlayer *p, const DtpkEvent *event)
{
    const unsigned channel = event->status & 15u;
    TrackChannel *c = &p->channels[channel];
    const uint8_t first = event->arguments[0] & 127u;
    const uint8_t second = event->arguments[1] & 127u;
    switch (event->status >> 4) {
    case 8:
        note_off(p, channel, first);
        return;
    case 9:
        if (second)
            play_note(p, channel, first, second);
        else
            note_off(p, channel, first);
        return;
    case 0xc:
        c->program = first;
        return;
    case 0xb:
        if (first != 1)
            return;
        c->modulation = second;
        break;
    case 0xe:
        c->bend = first;
        break;
    default:
        return;
    }
    if (!c->settings)
        return;
    for (unsigned i = 0; i < VF3_AICA_SLOT_COUNT; ++i) {
        const PlayingNote *note = &p->notes[i];
        if (!note->tone || note->channel != channel)
            continue;
        if ((event->status >> 4) == 0xe)
            write_slot(p, i, 0x18, note_pitch(c, note));
        else
            write_slot(p, i, 0x1c, note_lfo(c, note));
    }
}

DtpkPlayer *dtpk_player_create(const void *data, uint32_t size,
                               uint16_t command, uint8_t variant, uint8_t setup)
{
    if (!data || size > VF3_AICA_RAM_SIZE)
        return NULL;
    DtpkPlayer *p = calloc(1, sizeof *p);
    if (!p)
        return NULL;
    memcpy(p->ram, data, size);
    if (dtpk_parse(p->ram, size, &p->pack) ||
        dtpk_track_open(&p->pack, command, variant, &p->first)) {
        free(p);
        return NULL;
    }
    unsigned count = 0;
    for (unsigned i = 0; i < 16; ++i) {
        const uint8_t *record;
        uint8_t level;
        const int result = dtpk_channel_setup(&p->pack, setup, i, &record, &level);
        if (result < 0) {
            free(p);
            return NULL;
        }
        if (!result)
            continue;
        p->initial[i] = (TrackChannel){ record, record[2], record[3], level, 64, 0 };
        ++count;
    }
    if (!count) {
        free(p);
        return NULL;
    }
    dtpk_player_reset(p);
    return p;
}

void dtpk_player_destroy(DtpkPlayer *p)
{
    free(p);
}

void dtpk_player_reset(DtpkPlayer *p)
{
    p->track = p->first;
    p->frame = p->event_time = 0;
    p->next_slot = 0;
    p->finished = 0;
    memcpy(p->channels, p->initial, sizeof p->channels);
    memset(p->notes, 0, sizeof p->notes);
    reset_chip(&p->mixer, &p->model, p->ram);
}

uint64_t dtpk_player_duration_frames(const DtpkPlayer *p)
{
    DtpkTrackReader track = p->first;
    uint64_t ticks = 0;
    /* A repeating track may emit events forever. */
    for (unsigned i = 0; i < 1000000u; ++i) {
        DtpkEvent event;
        const int result = dtpk_track_next(&track, &event);
        if (result < 0)
            return 0;
        if (result == 0)
            return (ticks * DTPK_PCM_RATE + DTPK_TICKS_PER_SECOND - 1u)
                   / DTPK_TICKS_PER_SECOND;
        ticks += event.delay;
    }
    return 0;
}

void dtpk_player_render(DtpkPlayer *p, int16_t *stereo, size_t frames)
{
    for (size_t i = 0; i < frames; ++i, ++p->frame) {
        /* A tick is about 1 ms in the cold-boot trace. Carry the fraction
         * across notes and across SDL's block boundaries. */
        for (unsigned n = 0; !p->finished && p->event_time <= p->frame * DTPK_TICKS_PER_SECOND; ++n) {
            DtpkEvent event;
            if (n == 4096u || dtpk_track_next(&p->track, &event) != 1) {
                for (unsigned slot = 0; slot < VF3_AICA_SLOT_COUNT; ++slot)
                    if (p->notes[slot].tone)
                        release_note(p, slot);
                p->finished = 1;
                break;
            }
            apply_event(p, &event);
            p->event_time += (uint64_t)event.delay * DTPK_PCM_RATE;
        }
        vf3_aica_mixer_sample(&p->mixer, &stereo[2 * i + 1], &stereo[2 * i]);
    }
}

struct dtpk_effects {
    Dtpk banks[DTPK_EFFECT_BANKS];
    unsigned next_slot;
    vf3_aica_model model;
    vf3_aica_mixer mixer;
    uint8_t ram[VF3_AICA_RAM_SIZE];
};

/* Equal shares: a bank changes without moving the others. */
enum { EFFECT_SHARE = VF3_AICA_RAM_SIZE / DTPK_EFFECT_BANKS };

DtpkEffects *dtpk_effects_create(void)
{
    DtpkEffects *e = calloc(1, sizeof *e);
    if (e)
        dtpk_effects_stop(e);
    return e;
}

void dtpk_effects_destroy(DtpkEffects *e)
{
    free(e);
}

void dtpk_effects_stop(DtpkEffects *e)
{
    reset_chip(&e->mixer, &e->model, e->ram);
}

int dtpk_effects_bank(DtpkEffects *e, unsigned place, const void *data, uint32_t size)
{
    if (place >= DTPK_EFFECT_BANKS || (data && size > EFFECT_SHARE))
        return -1;
    dtpk_effects_stop(e);
    memset(&e->banks[place], 0, sizeof e->banks[place]);
    if (!data)
        return 0;
    uint8_t *ram = e->ram + place * EFFECT_SHARE;
    memcpy(ram, data, size);
    if (!dtpk_parse(ram, size, &e->banks[place]))
        return 0;
    memset(&e->banks[place], 0, sizeof e->banks[place]);
    return -1;
}

/* A free slot, or the next one in turn. */
static unsigned effect_slot(DtpkEffects *e)
{
    unsigned slot = e->next_slot;
    for (unsigned n = 0; n < VF3_AICA_SLOT_COUNT; ++n) {
        const unsigned candidate = (e->next_slot + n) % VF3_AICA_SLOT_COUNT;
        if (!vf3_aica_mixer_channel_state(&e->mixer, candidate)->enabled) {
            slot = candidate;
            break;
        }
    }
    e->next_slot = (slot + 1u) % VF3_AICA_SLOT_COUNT;
    return slot;
}

static unsigned play_effect_note(DtpkEffects *e, const Dtpk *pack, uint8_t key, uint8_t velocity)
{
    unsigned started = 0;
    for (unsigned layer = 0; layer < 4; ++layer) {
        DtpkNote note;
        if (dtpk_effect_note_get(pack, key, velocity, layer, &note) != 1)
            continue;
        const uint8_t *tone = note.tone;
        const int response = dtpk_velocity(pack, note.group[6], velocity);
        const unsigned level = response < 0 ? 0 : gain_scale((unsigned)response, tone[8] >> 1);
        const VoiceSettings voice = {
            .address = (unsigned)(note.wave.data - e->ram),
            .pitch = aica_pitch(signed_byte(tone[10]) * 256 + signed_byte(tone[11]) * 4),
            .lfo = word(tone + 0x30) & 0x7fffu,
            .pan = tone[6] & 31u, .send = tone[7] & 15u,
            .attenuation = level ? (255u - level) >> 1 : 255
        };
        start_voice(&e->mixer, effect_slot(e), &note, &voice);
        ++started;
    }
    return started;
}

unsigned dtpk_effects_play(DtpkEffects *e, uint16_t command, uint8_t variant)
{
    for (unsigned place = 0; place < DTPK_EFFECT_BANKS; ++place) {
        DtpkEventReader reader;
        if (!e->banks[place].data || dtpk_effect_open(&e->banks[place], command, variant, &reader))
            continue;
        /* These tracks are a handful of key-ons without delays. */
        unsigned started = 0;
        DtpkEvent event;
        for (unsigned n = 0; n < 32 && dtpk_event_next(&reader, &event) == 1; ++n)
            if (event.status >> 4 == 0xd)
                started += play_effect_note(e, &e->banks[place], event.arguments[0] & 127u,
                                            event.arguments[1] & 127u);
        return started;
    }
    return 0;
}

unsigned dtpk_effects_playing(DtpkEffects *e)
{
    unsigned count = 0;
    for (unsigned slot = 0; slot < VF3_AICA_SLOT_COUNT; ++slot)
        count += vf3_aica_mixer_channel_state(&e->mixer, slot)->enabled != 0;
    return count;
}

void dtpk_effects_render(DtpkEffects *e, int16_t *stereo, size_t frames)
{
    for (size_t i = 0; i < frames; ++i)
        vf3_aica_mixer_sample(&e->mixer, &stereo[2 * i + 1], &stereo[2 * i]);
}
