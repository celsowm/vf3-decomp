/* Native-view motion checks: the MT head clock and the title hands
 * (event decode, turn blend and wrist matrices). */
#include "native_view_support.h"

int check_fight_gaze(const char *path)
{
    FILE *samples = fopen(path, "r");
    if (!samples)
        return 1;
    unsigned costume, compared = 0, actors = 0;
    int maximum_error = 0;
    while (fscanf(samples, "%u", &costume) == 1) {
        float head[16], target[3];
        uint16_t turns[2][2];
        int expected[4];
        if (costume != 0 && costume != 20)
            goto failed;
        for (unsigned i = 0; i < 16; ++i)
            if (fscanf(samples, "%f", &head[i]) != 1)
                goto failed;
        for (unsigned i = 0; i < 3; ++i)
            if (fscanf(samples, "%f", &target[i]) != 1)
                goto failed;
        for (unsigned i = 0; i < 4; ++i) {
            int previous;
            if (fscanf(samples, "%d", &previous) != 1)
                goto failed;
            turns[i / 2][i % 2] = (uint16_t)previous;
        }
        for (unsigned i = 0; i < 4; ++i)
            if (fscanf(samples, "%d", &expected[i]) != 1)
                goto failed;

        vf3_native_eye_gaze_step(head, target, costume, false, turns);
        for (unsigned i = 0; i < 4; ++i) {
            const int error = abs((int16_t)turns[i / 2][i % 2] - expected[i]);
            if (error > 1)
                goto failed;
            if (error > maximum_error)
                maximum_error = error;
        }
        actors |= costume ? 2u : 1u;
        ++compared;
    }
    if (!feof(samples) || actors != 3)
        goto failed;
    fclose(samples);
    printf("Fight gaze: %u Flycast updates, maximum error %d turn unit.\n", compared, maximum_error);
    return 0;

failed:
    fclose(samples);
    fprintf(stderr, "Fight gaze differs at sample %u.\n", compared + 1);
    return 1;
}

int check_fight_faces(const char *archive)
{
    vf3_asset_pack pack;
    if (vf3_asset_pack_open(&pack, archive) != 0)
        return 1;
    blob head = {0}, motions = {0};
    MtFile mt = {0};
    int result = 1;
    if (load(&pack, "MOTHEAD.BIN", &head) || load(&pack, "MTAKIWOL.BIN", &motions) ||
        motions.size > UINT32_MAX || mt_parse(motions.data, (uint32_t)motions.size, &mt) != 0)
        goto done;
    static const uint8_t kinds[] = {0, 7};
    static const uint16_t knockout[] = {0x56a, 0x7c6};
    for (unsigned i = 0; i < SDL_arraysize(kinds); ++i) {
        vf3_native_motion_bank bank;
        vf3_native_motion_player player = {0};
        vf3_native_fighter fighter = {.fighter_kind = kinds[i], .pose = VF3_NATIVE_POSE_IDLE};
        if (vf3_native_motion_bank_load(&bank, &mt, kinds[i]) != 0)
            goto done;
        bank.mothead = head.data;
        bank.mothead_size = head.size;
        if (vf3_native_motion_player_step(&player, &bank, &fighter) != 0 || player.face_slot)
            goto done;
        /* The old 95/141 + 240 preview timer was not retail behaviour. */
        for (unsigned tick = 0; tick < 600; ++tick)
            if (vf3_native_fight_face_slot(&player, tick, i, true) != 1)
                goto done;
        fighter.pose = VF3_NATIVE_POSE_KNOCKOUT;
        if (vf3_native_motion_player_step(&player, &bank, &fighter) != 0 ||
            player.motion_id != knockout[i] || player.face_frame != 1 || player.face_slot != 14)
            goto done;
        if (vf3_native_fight_face_slot(&player, 98u, i, true) != 14)
            goto done;
        fighter.pose_frame = 16;
        if (vf3_native_motion_player_step(&player, &bank, &fighter) != 0 || player.face_slot != 14)
            goto done;
        /* The win pose closes the eyes on the motion frames MOTHEAD says, a
         * stage every two frames. */
        player = (vf3_native_motion_player){0};
        fighter.pose = VF3_NATIVE_POSE_WIN;
        static const struct { uint16_t frame; uint8_t slot; } lids[][9] = {
            {{1, 1}, {44, 4}, {46, 5}, {48, 6}, {50, 7}, {87, 6}, {89, 5}, {91, 4}, {93, 1}},
            {{1, 1}, {4, 4}, {6, 5}, {8, 6}, {10, 7}, {64, 6}, {66, 5}, {68, 4}, {70, 1}}};
        unsigned next = 0;
        uint8_t slot = 1;
        for (unsigned tick = 0; tick < 200; ++tick) {
            fighter.pose_frame = tick;
            if (vf3_native_motion_player_step(&player, &bank, &fighter) != 0)
                goto done;
            while (next < 9 && lids[i][next].frame <= player.face_frame)
                slot = lids[i][next++].slot;
            if (vf3_native_fight_face_slot(&player, tick, i, true) != slot)
                goto done;
        }
        if (next != 9)
            goto done;
    }
    puts("Akira and Wolf: MOTHEAD selects knockout face slot 14 at frame 1; the eyes close only where the win pose says.");
    result = 0;
done:
    if (result)
        fprintf(stderr, "fight faces: neutral idle or knockout face event mismatch\n");
    release(&head);
    release(&motions);
    vf3_asset_pack_close(&pack);
    return result;
}

int check_motion_clock(const char *archive, unsigned motion_id)
{
    vf3_asset_pack pack;
    if (vf3_asset_pack_open(&pack, archive) != 0)
        return 1;
    blob mothead = {0};
    const int loaded = load(&pack, "MOTHEAD.BIN", &mothead);
    vf3_asset_pack_close(&pack);
    MtHeadCursor cursor;
    if (loaded != 0 || mt_head_open(mothead.data, mothead.size, motion_id, &cursor) != 0) {
        fprintf(stderr, "motion clock: cannot open MOTHEAD row for motion %#x\n", motion_id);
        release(&mothead);
        return 1;
    }

    unsigned count, dispatched = 0;
    if (scanf("%u", &count) != 1 || !count) {
        release(&mothead);
        return 1;
    }
    for (unsigned index = 0; index < count; ++index) {
        unsigned offset, opcode, frame, due, ready;
        if (scanf("%x %x %u %u %u", &offset, &opcode, &frame, &due, &ready) != 5) {
            release(&mothead);
            return 1;
        }
        MtHeadCommand command;
        const int result = mt_head_next(&cursor, frame, &command);
        if (result != (ready ? MT_HEAD_COMMAND : MT_HEAD_WAIT) ||
            command.offset != offset || command.data[0] != opcode || command.frame != due) {
            fprintf(stderr, "motion %#x at frame %u: expected command %#x at %#x, due %u (%s)\n",
                    motion_id, frame, opcode, offset, due, ready ? "ready" : "waiting");
            release(&mothead);
            return 1;
        }
        if (ready && opcode == 0x13u) {
            MtHandEvent event;
            if (!mt_hand_event_read(command.data, command.size, false, &event)) {
                release(&mothead);
                return 1;
            }
        }
        dispatched += ready;
    }
    release(&mothead);
    printf("motion %#x: %u command decisions match (%u dispatched, %u pending)\n",
           motion_id, count, dispatched, count - dispatched);
    return 0;
}

static bool read_hand_words(int16_t words[VF3_NATIVE_HAND_TURN_COUNT])
{
    for (unsigned i = 0; i < VF3_NATIVE_HAND_TURN_COUNT; ++i)
        if (scanf("%hd", &words[i]) != 1)
            return false;
    return true;
}

int check_hand_event(void)
{
    uint8_t bytes[7];
    for (size_t i = 0; i < sizeof bytes; ++i) {
        unsigned value;
        if (scanf("%x", &value) != 1 || value > UINT8_MAX)
            return 1;
        bytes[i] = (uint8_t)value;
    }
    unsigned swapped, expected_hand;
    float expected_step, expected_phase;
    unsigned kind;
    if (scanf("%u %u %u %f %f", &kind, &swapped, &expected_hand, &expected_step, &expected_phase) != 5 ||
        kind > 12 || expected_hand > 1)
        return 1;
    MtHandEvent event;
    if (mt_hand_event_read(bytes, sizeof bytes - 1u, swapped != 0, &event) ||
        !mt_hand_event_read(bytes, sizeof bytes, swapped != 0, &event) || event.hand != expected_hand)
        return 1;

    vf3_native_hand_blend hand = {0};
    int16_t endpoints[2][VF3_NATIVE_HAND_TURN_COUNT], presets[4][VF3_NATIVE_HAND_TURN_COUNT];
    int16_t start[VF3_NATIVE_HAND_TURN_COUNT], target[VF3_NATIVE_HAND_TURN_COUNT];
    int16_t first[VF3_NATIVE_HAND_TURN_COUNT];
    if (!read_hand_words(hand.current) || !read_hand_words(start) || !read_hand_words(target) ||
        !read_hand_words(first))
        return 1;
    for (unsigned i = 0; i < 2; ++i)
        if (!read_hand_words(endpoints[i]))
            return 1;
    for (unsigned i = 0; i < 4; ++i)
        if (!read_hand_words(presets[i]))
            return 1;

    vf3_native_hand_blend hands[2];
    vf3_native_title_hands_init((uint8_t)kind, hands);
    hands[expected_hand] = hand;
    MtHeadCursor cursor = { .file = bytes, .end = sizeof bytes };
    const unsigned frame = bytes[1] | ((unsigned)bytes[2] << 8);
    vf3_native_title_hands_step((uint8_t)kind, hands, &cursor, frame, swapped != 0);
    const vf3_native_hand_blend *played = &hands[expected_hand];
    if (played->step != expected_step || played->phase != expected_phase ||
        memcmp(start, played->start, sizeof start) || memcmp(target, played->target, sizeof target) ||
        memcmp(first, played->current, sizeof first) || hands[expected_hand ^ 1u].phase != 1.0f) {
        fputs("title hand playback differs from the reference\n", stderr);
        return 1;
    }

    if (!vf3_native_hand_pose_start(&hand, event.pose, event.duration, endpoints, presets) ||
        hand.phase != 0.0f || hand.step != expected_step || memcmp(start, hand.start, sizeof start) ||
        memcmp(start, hand.current, sizeof start) || memcmp(target, hand.target, sizeof target)) {
        fputs("hand event: new blend differs from the reference\n", stderr);
        return 1;
    }
    if (!vf3_native_hand_turns_step(&hand.phase, hand.step, hand.start, hand.target, hand.current) ||
        hand.phase != expected_phase || memcmp(first, hand.current, sizeof first)) {
        fputs("hand event: first update differs from the reference\n", stderr);
        return 1;
    }
    printf("hand %u pose %u duration %u: blend start and first tick match\n",
           event.hand, event.pose, event.duration);
    return 0;
}

int check_hand_turns(void)
{
    unsigned cases;
    if (scanf("%u", &cases) != 1 || !cases)
        return 1;
    for (unsigned n = 0; n < cases; ++n) {
        float phase, step, expected_phase;
        int16_t start[VF3_NATIVE_HAND_TURN_COUNT], target[VF3_NATIVE_HAND_TURN_COUNT];
        int16_t actual[VF3_NATIVE_HAND_TURN_COUNT];
        if (scanf("%f %f %f", &phase, &step, &expected_phase) != 3)
            return 1;
        for (unsigned i = 0; i < VF3_NATIVE_HAND_TURN_COUNT; ++i)
            if (scanf("%hd %hd", &start[i], &target[i]) != 2)
                return 1;
        if (!vf3_native_hand_turns_step(&phase, step, start, target, actual) || phase != expected_phase) {
            fprintf(stderr, "hand update %u: phase %.9g, expected %.9g\n", n, (double)phase, (double)expected_phase);
            return 1;
        }
        for (unsigned i = 0; i < VF3_NATIVE_HAND_TURN_COUNT; ++i) {
            int16_t expected;
            if (scanf("%hd", &expected) != 1 || actual[i] != expected) {
                fprintf(stderr, "hand update %u: angle %u differs\n", n, i);
                return 1;
            }
        }
    }
    printf("hand blend: %u exact phases and %u exact angles\n", cases, cases * VF3_NATIVE_HAND_TURN_COUNT);
    return 0;
}

int check_hand_matrices(void)
{
    unsigned mirrored;
    float wrist[16], actual[VF3_NATIVE_HAND_PARTS][16];
    vf3_native_hand_geometry geometry;
    vf3_native_finger_turns turns[VF3_NATIVE_HAND_FINGERS];
    if (scanf("%u", &mirrored) != 1 || mirrored > 1)
        return 1;
    for (unsigned i = 0; i < 16; ++i)
        if (scanf("%f", &wrist[i]) != 1 || !isfinite(wrist[i]))
            return 1;
    for (unsigned i = 0; i < VF3_NATIVE_HAND_FINGERS; ++i) {
        float *origin = geometry.origin[i];
        float *length = geometry.length[i];
        vf3_native_finger_turns *angle = &turns[i];
        if (scanf("%f %f %f %f %f %hd %hd %hd %hd %hd", &origin[0], &origin[1], &origin[2],
                  &length[0], &length[1], &angle->x, &angle->z, &angle->y,
                  &angle->middle_y, &angle->tip_y) != 10)
            return 1;
    }
    vf3_native_hand_matrices(wrist, &geometry, turns, mirrored != 0, actual);
    float largest = 0.0f;
    for (unsigned part = 0; part < VF3_NATIVE_HAND_PARTS; ++part) {
        for (unsigned i = 0; i < 16; ++i) {
            float expected;
            if (scanf("%f", &expected) != 1 || !isfinite(expected) || !isfinite(actual[part][i]))
                return 1;
            largest = fmaxf(largest, fabsf(actual[part][i] - expected));
        }
    }
    printf("%u hand matrices, largest element error %.9g\n", VF3_NATIVE_HAND_PARTS, (double)largest);
    return largest > 0.000005f;
}
