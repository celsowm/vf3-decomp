/* DTPK container loader (clean-room, from docs/formats/DTPK.md).
 * Dreamcast-era AM2 "Data TransPacK" used for all VF3tb audio packs.
 */
#ifndef VF3_DTPK_H
#define VF3_DTPK_H

#include <stddef.h>
#include <stdint.h>

#define DTPK_MAGIC 0x4B505444u /* "DTPK" */
#define DTPK_MAX_SECTIONS 16

typedef struct dtpk_section {
    uint32_t offset; /* absolute offset into the container */
    uint32_t size;   /* byte size of section */
} DtpkSection;

typedef struct dtpk {
    uint32_t serial;  /* production-list ordinal */
    uint32_t size;    /* expected total size */
    uint32_t tag;     /* group classifier */
    int      nsections;
    DtpkSection sections[DTPK_MAX_SECTIONS];
    const uint8_t *data; /* borrowed; parse only keeps a view */
    uint32_t data_size;
} Dtpk;

/* Validate + parse header. Returns 0 on success. No allocation. */
int  dtpk_parse(const void *data, uint32_t size, Dtpk *out);
/* Get i-th section (0 if missing). */
int  dtpk_get(const Dtpk *p, int index, const uint8_t **ptr, uint32_t *size);

typedef struct dtpk_event_reader {
    const uint8_t *data;
    size_t size;
    size_t cursor;
    uint8_t running_status;
    uint8_t extended; /* Enables the three-byte 0xD0-family payload. */
} DtpkEventReader;

typedef struct dtpk_event {
    uint8_t status;
    uint8_t arguments[3]; /* Raw argument bytes, including the continuation bit. */
    uint8_t argument_count;
    uint16_t delay;
} DtpkEvent;

/* Read one packet. Returns 1 for an event, 0 at a consumed 0xff pattern
 * boundary, and -1 for invalid/truncated input. Failed reads keep the cursor. */
int dtpk_event_next(DtpkEventReader *reader, DtpkEvent *event);

typedef struct dtpk_track_reader {
    DtpkEventReader pattern;
    size_t header;
    size_t list;
    unsigned jumps; /* times the list has jumped: its loop */
} DtpkTrackReader;

/* Open a pattern-list track by its 16-bit command and variant. Returns 0 on
 * success, -1 for invalid data, or -2 for a missing or direct-stream track. */
int dtpk_track_open(const Dtpk *pack, uint16_t command, uint8_t variant,
                    DtpkTrackReader *reader);

/* Read a pattern packet or inline list command. Returns 1 for an event,
 * 0 at the end of the track, or -1 for invalid data. */
int dtpk_track_next(DtpkTrackReader *reader, DtpkEvent *event);

/* Open a direct-stream track, the form of the sound effects and voices: a few
 * packets read with dtpk_event_next.  Key-ons have status 0xD0 and name an
 * articulation of the effect program.  Returns as dtpk_track_open, with -2
 * for a pattern-list track. */
int dtpk_effect_open(const Dtpk *pack, uint16_t command, uint8_t variant,
                     DtpkEventReader *reader);

typedef enum dtpk_sample_format {
    DTPK_PCM16, DTPK_PCM8, DTPK_ADPCM, DTPK_ADPCM_STREAM
} DtpkSampleFormat;

typedef struct dtpk_sample {
    const uint8_t *data;
    uint32_t size;
    uint16_t loop_start, end;
    DtpkSampleFormat format;
    uint8_t loop;
} DtpkSample;

/* Read a package-local waveform (driver sample ID 0x100 + index). */
int dtpk_sample_get(const Dtpk *pack, unsigned index, DtpkSample *wave);

typedef struct dtpk_note {
    DtpkSample wave;
    const uint8_t *tone; /* Borrowed 64-byte articulation record. */
    const uint8_t *group; /* Borrowed 64-byte layer header. */
    uint8_t fixed_pitch;
} DtpkNote;

/* Resolve one program layer for a key and velocity. Returns 1 on a match,
 * 0 when the layer has no voice, -1 for invalid data, or -2 when it
 * references a waveform in a separate bank. */
int dtpk_note_get(const Dtpk *pack, uint8_t bank, uint8_t program,
                  uint8_t key, uint8_t velocity, unsigned layer, DtpkNote *note);

/* The same for the effect program, which has no bank or program number. */
int dtpk_effect_note_get(const Dtpk *pack, uint8_t key, uint8_t velocity,
                         unsigned layer, DtpkNote *note);

/* Get the 32-byte channel settings from a selectable package setup.
 * Returns 1 for a configured channel, 0 for an unused channel, or -1 for
 * invalid data. The record borrows the package's storage. */
int dtpk_channel_setup(const Dtpk *pack, uint8_t setup, unsigned channel,
                       const uint8_t **record, uint8_t *level);

/* Map velocity through a 128-entry response curve in the package. */
int dtpk_velocity(const Dtpk *pack, unsigned curve, uint8_t velocity);

#endif
