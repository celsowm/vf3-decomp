#include "dtpk.h"
#include <string.h>

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int dtpk_parse(const void *vdata, uint32_t size, Dtpk *out)
{
    const uint8_t *d = (const uint8_t *)vdata;
    Dtpk parsed = {0};
    uint32_t offs[DTPK_MAX_SECTIONS];
    int i, n;

    if (!out)
        return -1;
    memset(out, 0, sizeof *out);
    if (!d || size < 0x60)
        return -1;
    if (rd32(d) != DTPK_MAGIC)
        return -2;
    if (rd32(d + 8) != size)
        return -3;

    parsed.data = d;
    parsed.data_size = size;
    parsed.serial = rd32(d + 4);
    parsed.size = rd32(d + 8);
    parsed.tag = rd32(d + 0x10);

    for (i = 0; i < DTPK_MAX_SECTIONS; ++i)
        offs[i] = rd32(d + 0x20 + i * 4);

    /* Non-zero directory entries are sorted offsets; zero slots may be interleaved. */
    n = 0;
    for (i = 0; i < DTPK_MAX_SECTIONS; ++i) {
        if (!offs[i])
            continue;
        if ((n == 0 && offs[i] != 0x60u) || offs[i] < 0x60u ||
            offs[i] >= size ||
            (n && offs[i] <= parsed.sections[n - 1].offset))
            return -4;
        parsed.sections[n].offset = offs[i];
        ++n;
    }
    if (n == 0)
        return -4;
    parsed.nsections = n;
    for (i = 0; i < n; ++i) {
        uint32_t end = (i + 1 < n) ? parsed.sections[i + 1].offset : size;
        if (end <= parsed.sections[i].offset)
            return -4;
        parsed.sections[i].size = end - parsed.sections[i].offset;
    }
    *out = parsed;
    return 0;
}

int dtpk_get(const Dtpk *p, int index, const uint8_t **ptr, uint32_t *size)
{
    if (!ptr || !size)
        return -1;
    *ptr = NULL;
    *size = 0;
    if (!p || !p->data || p->data_size < 0x60u ||
        p->size != p->data_size || index < 0 || p->nsections <= 0 ||
        p->nsections > DTPK_MAX_SECTIONS || index >= p->nsections)
        return -1;
    if (p->sections[index].offset < 0x60u ||
        p->sections[index].offset >= p->data_size ||
        !p->sections[index].size ||
        p->sections[index].size > p->data_size - p->sections[index].offset)
        return -1;
    *ptr = p->data + p->sections[index].offset;
    *size = p->sections[index].size;
    return 0;
}

int dtpk_event_next(DtpkEventReader *reader, DtpkEvent *event)
{
    static const uint8_t argument_counts[] = {1, 2, 2, 2, 1, 1, 1, 2};
    if (!reader || !event || !reader->data || reader->cursor >= reader->size)
        return -1;

    DtpkEvent next = {0};
    size_t cursor = reader->cursor;
    const uint8_t first = reader->data[cursor];
    if (first == 0xffu) {
        reader->cursor = cursor + 1;
        *event = next;
        return 0;
    }
    next.status = reader->running_status;
    if (first & 0x80u) {
        next.status = first;
        ++cursor;
    }
    if (next.status < 0x80u || next.status == 0xffu)
        return -1;

    const unsigned family = (next.status >> 4) & 7u;
    next.argument_count = argument_counts[family];
    if (family == 5u && reader->extended)
        next.argument_count = 3;
    if (reader->size - cursor < next.argument_count)
        return -1;

    memcpy(next.arguments, reader->data + cursor, next.argument_count);
    cursor += next.argument_count;
    if (!(next.arguments[next.argument_count - 1] & 0x80u)) {
        if (cursor == reader->size)
            return -1;
        const uint8_t delay = reader->data[cursor++];
        next.delay = delay;
        if (delay & 0x80u) {
            if (cursor == reader->size)
                return -1;
            next.delay = (uint16_t)(((delay & 0x7fu) << 7) | reader->data[cursor++]);
        }
    }

    reader->cursor = cursor;
    reader->running_status = next.status;
    *event = next;
    return 1;
}

static int raw_section(const Dtpk *pack, unsigned slot, const uint8_t **data,
                       uint32_t *size)
{
    if (!pack || !pack->data || pack->data_size < 0x60u)
        return -1;
    const uint32_t directory = rd32(pack->data + 0x20 + 4u * slot);
    if (!directory)
        return -2;
    if (directory >= pack->data_size)
        return -1;
    for (int i = 0; i < pack->nsections; ++i) {
        if (dtpk_get(pack, i, data, size))
            return -1;
        if (*data == pack->data + directory)
            return 0;
    }
    return -1;
}

/* Find a track's header in raw slot 3. */
static int find_track(const Dtpk *pack, uint16_t command, uint8_t variant,
                      const uint8_t **table, uint32_t *table_size, size_t *track)
{
    const int section = raw_section(pack, 3, table, table_size);
    if (section)
        return section;
    const uint8_t *data = *table;
    const uint32_t size = *table_size;
    if (!size || size < 4u + 4u * (data[0] + 1u))
        return -1;

    size_t variants = 0;
    for (unsigned i = 0; i <= data[0]; ++i) {
        const uint32_t entry = rd32(data + 4u + 4u * i);
        if (entry >> 16 == command) {
            variants = entry & 0xffffu;
            break;
        }
    }
    if (!variants)
        return -2;
    if (variants >= size || size - variants < 4u + 4u * (data[variants] + 1u))
        return -1;
    if (variant > data[variants])
        return -2;
    const size_t header = rd32(data + variants + 4u + 4u * variant);
    if (!header)
        return -2;
    if (header >= size || size - header < 2u)
        return -1;
    *track = header;
    return 0;
}

int dtpk_effect_open(const Dtpk *pack, uint16_t command, uint8_t variant,
                     DtpkEventReader *reader)
{
    const uint8_t *data;
    uint32_t size;
    size_t header;
    if (!reader)
        return -1;
    memset(reader, 0, sizeof *reader);
    const int found = find_track(pack, command, variant, &data, &size, &header);
    if (found)
        return found;
    if (!(data[header] & 0x80u))
        return -2;
    *reader = (DtpkEventReader){ .data = data, .size = size, .cursor = header + 1u,
                                 .extended = 1 };
    return 0;
}

int dtpk_track_open(const Dtpk *pack, uint16_t command, uint8_t variant,
                    DtpkTrackReader *reader)
{
    const uint8_t *data;
    uint32_t size;
    size_t header;
    if (!reader)
        return -1;
    memset(reader, 0, sizeof *reader);
    const int found = find_track(pack, command, variant, &data, &size, &header);
    if (found)
        return found;
    if (size - header < 8u)
        return -1;
    if (data[header] & 0x80u)
        return -2;

    reader->pattern = (DtpkEventReader){ .data = data, .size = size, .cursor = SIZE_MAX };
    reader->header = header;
    reader->list = header + 4;
    return 0;
}

int dtpk_sample_get(const Dtpk *pack, unsigned index, DtpkSample *wave)
{
    const uint8_t *table;
    uint32_t size;
    if (!wave || raw_section(pack, 7, &table, &size) || size < 4)
        return -1;
    /* The first word is the last sample index, not the count: the records run
     * one further, and the first waveform follows them. */
    const uint32_t last = rd32(table);
    if (last >= (size - 4u) / 16u || index > last)
        return -1;
    const uint8_t *record = table + 4u + 16u * index;
    const uint32_t address = rd32(record);
    const uint32_t offset = address & 0x7fffffu;
    const uint32_t table_start = (uint32_t)(table - pack->data);
    DtpkSample sample = {
        .size = rd32(record + 12),
        .loop_start = rd16(record + 4),
        .end = rd16(record + 6),
        .format = (DtpkSampleFormat)((address >> 23) & 3u),
        .loop = (uint8_t)((address >> 25) & 1u)
    };
    if (offset < table_start + 4u + 16u * (last + 1u) || offset >= table_start + size ||
        !sample.end || sample.size > table_start + size - offset ||
        (sample.loop && sample.loop_start >= sample.end))
        return -1;
    uint32_t required = sample.end;
    if (sample.format == DTPK_PCM16)
        required *= 2;
    else if (sample.format >= DTPK_ADPCM)
        required = (required + 1u) / 2u;
    if (required > sample.size)
        return -1;
    sample.data = pack->data + offset;
    *wave = sample;
    return 0;
}

static int program_offset(const uint8_t *data, uint32_t size,
                          unsigned entry, uint32_t *offset)
{
    if (size < 2u)
        return -1;
    if (entry > data[0])
        return 0;
    const unsigned field = 2u + 2u * entry;
    if (size < field + 2u)
        return -1;
    *offset = rd16(data + field);
    if (*offset >= size)
        return -1;
    return *offset ? 1 : 0;
}

int dtpk_channel_setup(const Dtpk *pack, uint8_t setup, unsigned channel,
                       const uint8_t **record, uint8_t *level)
{
    const uint8_t *data;
    uint32_t size;
    if (!record || channel >= 16u || raw_section(pack, 0, &data, &size) || size < 4u)
        return -1;
    *record = NULL;
    if (setup >= data[0])
        return 0;
    if (size < 6u + 2u * setup)
        return -1;
    const uint32_t offset = rd16(data + 4u + 2u * setup);
    if (!offset)
        return 0;
    if (offset >= size || size - offset < 8u)
        return -1;
    data += offset;
    size -= offset;
    if (level)
        *level = data[1];
    if (data[0] == 0xffu)
        return 0;
    const unsigned count = data[0] + 1u;
    if (count > (size - 8u) / 32u)
        return -1;
    for (unsigned i = 0; i < count; ++i) {
        const uint8_t *entry = data + 8u + 32u * i;
        if ((entry[1] & 0xfu) == channel) {
            *record = entry;
            return 1;
        }
    }
    return 0;
}

static int program_note(const Dtpk *pack, const uint8_t *data, uint32_t size,
                        uint8_t key, uint8_t velocity, unsigned layer, DtpkNote *note)
{
    uint32_t offset;
    if (size < 16u)
        return -1;
    const unsigned mode = data[0];
    offset = rd16(data + 8u + 2u * layer);
    if (!offset)
        return 0;
    if (offset >= size || size - offset < 64u)
        return -1;
    const uint8_t *group = data + offset;
    const uint32_t length = size - offset;
    uint32_t tone = 64;
    unsigned zone = 0;
    switch (mode) {
    case 0:
        if (velocity < group[2] || velocity > group[3])
            return 0;
        for (; zone <= group[0]; ++zone, tone += 64) {
            if (tone >= length || length - tone < 64u)
                return -1;
            if (key <= group[tone])
                break;
        }
        if (zone > group[0])
            return 0;
        break;
    case 1:
        if (length < 66u)
            return -1;
        if (key < group[64] || key > group[65])
            return 0;
        zone = 66u + 2u * (key - group[64]);
        if (zone >= length || length - zone < 2u)
            return -1;
        tone = rd16(group + zone);
        if (!tone)
            return 0;
        break;
    case 2:
        if (key > group[0])
            return 0;
        tone += 64u * key;
        break;
    default:
        return -1;
    }
    if (tone >= length || length - tone < 64u)
        return -1;
    const uint8_t *articulation = group + tone;
    if (mode && (velocity < articulation[0x20] || velocity > articulation[0x21]))
        return 0;
    const unsigned sample_id = rd16(articulation + 2);
    if (sample_id < 0x100u)
        return -2;
    DtpkNote voice = {
        .tone = articulation, .group = group, .fixed_pitch = (uint8_t)(mode != 0)
    };
    if (dtpk_sample_get(pack, sample_id - 0x100u, &voice.wave))
        return -1;
    *note = voice;
    return 1;
}

int dtpk_note_get(const Dtpk *pack, uint8_t bank, uint8_t program,
                  uint8_t key, uint8_t velocity, unsigned layer, DtpkNote *note)
{
    const uint8_t *data;
    uint32_t size, offset;
    if (!note || key > 127u || velocity > 127u || layer >= 4u ||
        raw_section(pack, 1, &data, &size))
        return -1;
    int result = program_offset(data, size, bank, &offset);
    if (result <= 0)
        return result;
    data += offset;
    size -= offset;
    result = program_offset(data, size, program, &offset);
    if (result <= 0)
        return result;
    return program_note(pack, data + offset, size - offset, key, velocity, layer, note);
}

int dtpk_effect_note_get(const Dtpk *pack, uint8_t key, uint8_t velocity,
                         unsigned layer, DtpkNote *note)
{
    const uint8_t *data;
    uint32_t size;
    if (!note || key > 127u || velocity > 127u || layer >= 4u ||
        raw_section(pack, 4, &data, &size))
        return -1;
    return program_note(pack, data, size, key, velocity, layer, note);
}

int dtpk_velocity(const Dtpk *pack, unsigned curve, uint8_t velocity)
{
    const uint8_t *data;
    uint32_t size;
    if (velocity > 127u || raw_section(pack, 2, &data, &size) || size < 4u)
        return -1;
    const unsigned maximum = rd32(data);
    if (curve > maximum)
        curve = 0;
    if (curve >= (size - 4u) / 128u)
        return -1;
    return data[4u + 128u * curve + velocity];
}

int dtpk_track_next(DtpkTrackReader *reader, DtpkEvent *event)
{
    if (!reader || !event || !reader->pattern.data || reader->header >= reader->pattern.size)
        return -1;
    DtpkTrackReader next = *reader;
    const uint8_t *data = next.pattern.data;
    const size_t size = next.pattern.size;

    /* A malformed list can loop forever without emitting an event. */
    for (size_t steps = 0; steps <= size / 4; ++steps) {
        if (next.pattern.cursor != SIZE_MAX) {
            const int result = dtpk_event_next(&next.pattern, event);
            if (result < 0)
                return -1;
            if (result > 0) {
                *reader = next;
                return 1;
            }
            next.pattern.cursor = SIZE_MAX;
        }
        if (next.list == SIZE_MAX) {
            *reader = next;
            return 0;
        }
        if (next.list >= size || size - next.list < 4u)
            return -1;

        const uint32_t entry = rd32(data + next.list);
        next.list += 4;
        const uint8_t kind = (uint8_t)(entry >> 24);
        const uint32_t relative = entry & 0xffffffu;
        if (kind == 0x80u) {
            *event = (DtpkEvent){ .status = (uint8_t)(entry >> 16),
                .arguments = { (uint8_t)(entry >> 8), (uint8_t)entry }, .argument_count = 2 };
            *reader = next;
            return 1;
        }
        if (kind && kind != 0x90u) {
            next.list = SIZE_MAX;
            if (!relative) {
                *reader = next;
                *event = (DtpkEvent){0};
                return 0;
            }
        }
        if (relative >= size - next.header)
            return -1;
        const size_t target = next.header + relative;
        if (kind == 0x90u) {
            next.list = target;
            ++next.jumps;
        } else
            next.pattern.cursor = target;
    }
    return -1;
}
