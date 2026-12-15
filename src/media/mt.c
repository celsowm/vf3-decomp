#include "mt.h"

#include <stdlib.h>
#include <string.h>

enum { MT_HEAD_HEADER_SIZE = 12, MT_HEAD_COUNTER_VULNERABLE = 0x00800000 };

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

bool mt_hand_event_read(const void *data, size_t size, bool hands_swapped,
                        MtHandEvent *out)
{
    const uint8_t *bytes = data;
    if (!bytes || !out || size < 7u || bytes[0] != 0x13u || bytes[4] > 35u)
        return false;
    const MtHandEvent event = {
        (bytes[3] != 0) == hands_swapped,
        bytes[4],
        (uint16_t)(bytes[5] | (uint16_t)(bytes[6] << 8))
    };
    *out = event;
    return true;
}

static int head_record(const uint8_t *file, size_t size, unsigned motion_id,
                       size_t *first, size_t *last)
{
    const unsigned entries = 2959;
    const size_t table_size = entries * 4u;
    if (!file || size <= table_size || !motion_id || motion_id > entries)
        return MT_HEAD_INVALID;

    const size_t start = rd32(file + (motion_id - 1u) * 4u);
    if (start < table_size || start >= size)
        return MT_HEAD_INVALID;
    size_t end = size;
    for (unsigned i = 0; i < entries; ++i) {
        const size_t offset = rd32(file + i * 4u);
        if (offset && (offset < table_size || offset >= size))
            return MT_HEAD_INVALID;
        if (offset > start && offset < end)
            end = offset;
    }
    if (end - start <= MT_HEAD_HEADER_SIZE)
        return MT_HEAD_INVALID;
    *first = start + MT_HEAD_HEADER_SIZE;
    *last = end;
    return 0;
}

int mt_head_initial_link(const void *data, size_t size, unsigned motion_id, uint16_t *linked)
{
    /* Initialization command lengths read by 0x8c0ae0a4. */
    static const uint8_t sizes[] = {
        12, 3, 7, 22, 15, 8, 9, 3, 0, 12, 6, 11, 4, 3, 15, 3, 2, 7, 5, 3, 11, 13, 0
    };
    const uint8_t *file = data;
    size_t pos, end;
    if (!linked || head_record(file, size, motion_id & 0x1fffu, &pos, &end) != 0)
        return MT_HEAD_INVALID;
    while (pos < end) {
        const uint8_t opcode = file[pos];
        if (opcode == 0 || opcode == 8)
            return MT_HEAD_DONE;
        if (opcode >= sizeof sizes || sizes[opcode] == 0)
            return MT_HEAD_UNSUPPORTED;
        if (sizes[opcode] > end - pos)
            return MT_HEAD_INVALID;
        if (opcode == 1) {
            *linked = (uint16_t)(file[pos + 1] | ((uint16_t)file[pos + 2] << 8));
            return MT_HEAD_COMMAND;
        }
        pos += sizes[opcode];
    }
    return MT_HEAD_INVALID;
}

bool mt_head_motion_info(const void *data, size_t size, unsigned motion_id,
                         MtHeadMotionInfo *out)
{
    size_t start, end;
    if (!out || head_record(data, size, motion_id, &start, &end) != 0)
        return false;
    const uint8_t *record = (const uint8_t *)data + start - 12u;
    *out = (MtHeadMotionInfo){
        .flags = rd32(record),
        .loop_seed = (uint16_t)(record[6] | ((uint16_t)record[7] << 8)),
    };
    return true;
}

static const uint8_t head_init_sizes[] = {
    /* 0x0c0ad7d4 records the successor and continues at the next opcode. */
    [0x01] = 3, [0x02] = 7, [0x03] = 22, [0x04] = 15, [0x05] = 8, [0x06] = 9,
    [0x07] = 3, [0x0a] = 6, [0x0b] = 11, [0x0c] = 4, [0x14] = 11, [0x16] = 2,
};

bool mt_head_strike(const void *data, size_t size, unsigned motion_id, MtHeadStrike *out)
{
    const uint8_t *file = data;
    size_t start, end;
    if (!out || head_record(file, size, motion_id, &start, &end) != 0)
        return false;
    /* The motion installer at 0x0c0ad47c copies header word 0 into the
     * active flags used by the contact resolver. */
    MtHeadStrike strike = {
        .counter_vulnerable = (rd32(file + start - MT_HEAD_HEADER_SIZE) & MT_HEAD_COUNTER_VULNERABLE) != 0
    };
    for (size_t pos = start; pos < end;) {
        const uint8_t opcode = file[pos];
        if (!opcode || opcode == 8) {
            if (!strike.first || strike.end <= strike.first || !strike.damage)
                return false;
            *out = strike;
            return true;
        }
        if (opcode >= sizeof head_init_sizes || !head_init_sizes[opcode] ||
            head_init_sizes[opcode] > end - pos)
            return false;
        const uint8_t *args = file + pos + 1;
        if (opcode == 2) {
            strike.first = (uint16_t)(args[0] | (args[1] << 8));
            strike.end = (uint16_t)(args[2] | (args[3] << 8));
        } else if (opcode == 4) {
            strike.damage = args[2];
            /* 0x0c0ada38 installs this word at actor +0x1a24. */
            strike.hit_flags = rd32(args + 5);
        }
        pos += head_init_sizes[opcode];
    }
    return false;
}

int mt_head_open(const void *data, size_t size, unsigned motion_id, MtHeadCursor *out)
{
    const uint8_t *file = data;
    size_t start, end;
    if (!out || head_record(file, size, motion_id, &start, &end) != 0)
        return MT_HEAD_INVALID;
    for (size_t pos = start; pos < end;) {
        const uint8_t opcode = file[pos];
        if (opcode == 0 || opcode == 8) {
            if (opcode == 8 && end - pos < 2u)
                return MT_HEAD_INVALID;
            *out = (MtHeadCursor){file, pos + (opcode == 8), end};
            return 0;
        }
        if (opcode >= sizeof head_init_sizes || !head_init_sizes[opcode])
            return MT_HEAD_UNSUPPORTED;
        if (head_init_sizes[opcode] > end - pos)
            return MT_HEAD_INVALID;
        pos += head_init_sizes[opcode];
    }
    return MT_HEAD_INVALID;
}

int mt_head_next(MtHeadCursor *cursor, uint32_t frame, MtHeadCommand *out)
{
    static const uint8_t sizes[] = {
        [0x04] = 7, [0x09] = 4, [0x0f] = 7, [0x11] = 4,
        [0x12] = 4, [0x13] = 7, [0x1c] = 4,
    };
    if (!cursor || !cursor->file || !out || cursor->next >= cursor->end)
        return MT_HEAD_INVALID;
    const size_t offset = cursor->next;
    const uint8_t *bytes = cursor->file + offset;
    const uint8_t opcode = bytes[0];
    if (!opcode)
        return MT_HEAD_DONE;
    if (cursor->end - offset < 3u)
        return MT_HEAD_INVALID;
    const uint16_t due = (uint16_t)(bytes[1] | ((uint16_t)bytes[2] << 8));
    if (frame < due) {
        *out = (MtHeadCommand){bytes, offset, 0, due};
        return MT_HEAD_WAIT;
    }
    if (opcode >= sizeof sizes || !sizes[opcode])
        return MT_HEAD_UNSUPPORTED;
    const size_t size = sizes[opcode];
    if (size > cursor->end - offset)
        return MT_HEAD_INVALID;
    *out = (MtHeadCommand){bytes, offset, size, due};
    cursor->next += size;
    return MT_HEAD_COMMAND;
}

int mt_parse(const void *vdata, uint32_t size, MtFile *out)
{
    const uint8_t *d = (const uint8_t *)vdata;
    uint32_t i, n = 0, first = 0;
    if (!out)
        return -1;
    memset(out, 0, sizeof *out);
    if (!d || size < MT_PAYLOAD_FLOOR)
        return -1;
    for (i = 0; i < MT_SLOTS; ++i) {
        uint32_t v = rd32(d + i * 4);
        if (!v)
            continue;
        if (v < MT_PAYLOAD_FLOOR || v >= size)
            return -3;
        if (!first || v < first)
            first = v;
        ++n;
    }
    if (!n)
        return -2;
    out->data = d;
    out->size = size;
    out->first_record_off = first;
    out->count = n;
    return 0;
}

int mt_record(const MtFile *f, uint32_t slot, uint32_t *off_out,
              uint32_t *len_out)
{
    uint32_t off, next_off, i;
    if (!f || !f->data || !off_out || !len_out || slot >= MT_SLOTS ||
        f->size < MT_PAYLOAD_FLOOR)
        return -1;
    off = rd32(f->data + slot * 4u);
    if (!off)
        return -2;
    if (off < MT_PAYLOAD_FLOOR || off >= f->size)
        return -3;
    next_off = f->size;
    for (i = 0; i < MT_SLOTS; ++i) {
        const uint32_t candidate = rd32(f->data + i * 4u);
        if (!candidate)
            continue;
        if (candidate < MT_PAYLOAD_FLOOR || candidate >= f->size)
            return -3;
        if (candidate > off && candidate < next_off)
            next_off = candidate;
    }
    if (next_off <= off)
        return -3;
    *off_out = off;
    *len_out = next_off - off;
    return 0;
}

int mt_motion_view(const MtFile *f, uint32_t motion_id, MtMotionView *out)
{
    MtMotionView view;
    uint32_t first_slot, record_off[3], record_len[3];
    uint32_t keyed_channels = 0;
    uint64_t time_bytes = 0, tuple_bytes = 0;
    uint32_t count_index = 0;

    if (!out)
        return -1;
    memset(out, 0, sizeof *out);
    memset(&view, 0, sizeof view);
    if (!f || !f->data || f->size < MT_PAYLOAD_FLOOR ||
        motion_id == 0 || motion_id > MT_MOTION_ROWS)
        return -1;

    first_slot = (motion_id - 1u) * 3u;
    for (uint32_t part = 0; part < 3u; ++part) {
        const uint32_t slot = first_slot + part;
        const uint32_t offset = rd32(f->data + slot * 4u);
        if (offset == 0u) {
            if (part == 0u &&
                rd32(f->data + (first_slot + 1u) * 4u) == 0u &&
                rd32(f->data + (first_slot + 2u) * 4u) == 0u)
                return -2;
            return -3;
        }
        if (mt_record(f, slot, &record_off[part], &record_len[part]) != 0 ||
            record_off[part] != offset)
            return -3;
        view.source_offsets[part] = offset;
    }

    /* 0x8c09d5ae reads the descriptor word, then unpacks 16 opcode bytes
     * beginning at +2. The evaluator's count cursor pre-increments the
     * pointer it receives, so count bytes begin at +18 (the pointer itself is
     * +17). */
    if (record_len[0] < 18u)
        return -3;
    view.descriptor_word = (uint16_t)((uint16_t)f->data[record_off[0]] |
        ((uint16_t)f->data[record_off[0] + 1u] << 8));
    /* The installer at 0x8c0ad43a masks the descriptor before writing actor+0x1A00. */
    view.initial_cycle = view.descriptor_word & 0x0fffu;
    for (uint32_t byte_index = 0; byte_index < 16u; ++byte_index) {
        const uint8_t packed = f->data[record_off[0] + 2u + byte_index];
        for (uint32_t field = 0; field < 4u; ++field) {
            const uint32_t channel = byte_index * 4u + field;
            const uint8_t op = (uint8_t)((packed >> (6u - field * 2u)) & 3u);
            if (channel < MT_MOTION_CHANNELS) {
                view.ops[channel] = op;
                if (op >= 2u)
                    ++keyed_channels;
            }
        }
    }
    if (keyed_channels > record_len[0] - 18u)
        return -3;

    view.motion_id = motion_id;
    view.counts = f->data + record_off[0] + 18u;
    view.counts_size = keyed_channels;
    for (uint32_t channel = 0; channel < MT_MOTION_CHANNELS; ++channel) {
        const uint8_t op = view.ops[channel];
        uint32_t count = 0;
        if (op >= 2u)
            count = view.counts[count_index++];
        time_bytes += count;
        if (op == 1u)
            tuple_bytes += 4u;
        else if (op == 2u)
            tuple_bytes += ((uint64_t)count + 2u) * 4u;
        else if (op >= 3u)
            /* Both exact-key and interpolated cubic channels consume this span. */
            tuple_bytes += (uint64_t)count * 12u + 16u;
        if (time_bytes > SIZE_MAX || tuple_bytes > SIZE_MAX)
            return -3;
    }
    if (time_bytes > record_len[1] || tuple_bytes > record_len[2])
        return -3;

    view.times = f->data + record_off[1];
    view.times_size = (size_t)time_bytes;
    view.tuples = f->data + record_off[2];
    view.tuples_size = (size_t)tuple_bytes;
    *out = view;
    return 0;
}

typedef struct {
    uint32_t slot;
    uint32_t off;
    uint32_t len;
} MtRow;

static int row_by_offset(const void *a, const void *b)
{
    const MtRow *left = (const MtRow *)a;
    const MtRow *right = (const MtRow *)b;
    if (left->off < right->off) return -1;
    if (left->off > right->off) return 1;
    if (left->slot < right->slot) return -1;
    if (left->slot > right->slot) return 1;
    return 0;
}

static int row_by_slot(const void *a, const void *b)
{
    const MtRow *left = (const MtRow *)a;
    const MtRow *right = (const MtRow *)b;
    if (left->slot < right->slot) return -1;
    if (left->slot > right->slot) return 1;
    return 0;
}

int mt_each(const MtFile *f, void (*cb)(uint32_t slot, uint32_t off,
                                        uint32_t len, void *ctx),
            void *ctx)
{
    MtRow *rows;
    uint32_t n = 0;
    if (!f || !f->data || !cb || f->size < MT_PAYLOAD_FLOOR)
        return -1;
    rows = (MtRow *)malloc((size_t)MT_SLOTS * sizeof *rows);
    if (!rows)
        return -1;
    for (uint32_t slot = 0; slot < MT_SLOTS; ++slot) {
        const uint32_t off = rd32(f->data + slot * 4u);
        if (!off)
            continue;
        if (off < MT_PAYLOAD_FLOOR || off >= f->size) {
            free(rows);
            return -3;
        }
        rows[n].slot = slot;
        rows[n].off = off;
        rows[n].len = 0;
        ++n;
    }
    if (!n) {
        free(rows);
        return 0;
    }
    qsort(rows, n, sizeof *rows, row_by_offset);
    for (uint32_t i = 0; i < n;) {
        uint32_t end = i + 1;
        while (end < n && rows[end].off == rows[i].off)
            ++end;
        const uint32_t next_off = end < n ? rows[end].off : f->size;
        if (next_off <= rows[i].off) {
            free(rows);
            return -3;
        }
        for (uint32_t j = i; j < end; ++j)
            rows[j].len = next_off - rows[j].off;
        i = end;
    }
    qsort(rows, n, sizeof *rows, row_by_slot);
    for (uint32_t i = 0; i < n; ++i)
        cb(rows[i].slot, rows[i].off, rows[i].len, ctx);
    free(rows);
    return 0;
}
