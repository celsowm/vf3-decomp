/* Opening camera, motion sequencing and fighter drawing. */
#include "native_port_title.h"
#include "retail/fighter_pieces.h"
#include "pol.h"
#include "pose_data.h"
#include "pvr_texture.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool vf3_title_pair_time(const vf3_title_data *data, const vf3_title_travel *travel,
                            uint64_t fields,
                            size_t *pair, uint16_t *local_time)
{
    /* The first authored key is active at entry. Each title update in the
     * captured 3D passage spans three NTSC fields. */
    uint64_t time = 1u + fields / 3u;
    for (size_t i = 0; i < data->pair_count; ++i) {
        vf3_title_pair_offsets offsets;
        if (!vf3_title_data_pair_offsets(data, i, &offsets))
            return false;
        const uint16_t ticks = vf3_title_travel_ticks(travel, i);
        if (ticks) {
            if (time <= ticks || i + 1 == data->pair_count) {
                *pair = i;
                *local_time = (uint16_t)SDL_min(time, ticks);
                return true;
            }
            time -= ticks;
            continue;
        }
        if (time < offsets.duration || i + 1 == data->pair_count) {
            *pair = i;
            *local_time = (uint16_t)SDL_min(time, offsets.duration - 1u);
            return true;
        }
        time -= offsets.duration;
    }
    return false;
}

bool vf3_title_sample_camera(const vf3_title_data *data, size_t pair, uint16_t time,
                                vf3_stage_camera *camera)
{
    vf3_title_camera_record record;
    vf3_title_pair_offsets offsets;
    if (!vf3_title_data_pair_offsets(data, pair, &offsets))
        return false;
    if (!vf3_title_data_camera_at(data, pair, SDL_min(time, offsets.duration - 1u), &record)) {
        vf3_title_pair_offsets previous;
        if (!pair || !vf3_title_data_pair_offsets(data, pair - 1, &previous) ||
            !vf3_title_data_camera_at(data, pair - 1, previous.duration - 1, &record))
            return false;
    }
    *camera = vf3_stage_camera_look_at(record.eye, record.target, 0x2000u);
    return true;
}

static bool draw_title_slot(SDL_Renderer *renderer, vf3_fighter_view *view, uint32_t slot,
    const vf3_native_fighter *fighter, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    unsigned attachment, vf3_stage_projection root, bool required)
{
    for (uint32_t i = 0; i < view->scene.model_count; ++i) {
        const PolModel *model = &view->scene.models[i];
        if (model->slot_index != slot)
            continue;
        for (uint32_t mesh = 0; mesh < model->mesh_count; ++mesh) {
            if (vf3_fighter_view_draw_attachment_mesh(renderer, view, fighter, model->first_mesh + mesh,
                    matrices, NULL, attachment, NULL, root.x, root.y, root.scale) != 0)
                return false;
        }
        return model->mesh_count > 0 || !required;
    }
    return !required;
}

void vf3_port_costume_move_cloth(title_costume_view *view, const vf3_retail_cloth *cloth)
{
    PolScene *scene = &view->body.scene;
    for (uint32_t m = 0; m < scene->mesh_count; ++m) {
        const PolMesh *mesh = &scene->meshes[m];
        /* The body is the first chain and each panel the next. */
        if (!mesh->linked || !mesh->chain || mesh->chain > cloth->panels)
            continue;
        const unsigned panel = mesh->chain - 1u, count = cloth->count[panel];
        unsigned first = 0;
        for (unsigned i = 0; i < panel; ++i) first += cloth->count[i];
        for (uint32_t i = mesh->first_index; i < mesh->first_index + mesh->index_count; ++i) {
            PolMeshVertex *vertex = &scene->vertices[scene->indices[i]];
            if (vertex->source >= 2u * count)
                continue;
            /* The other face has the same points and looks the other way. */
            const float side = vertex->source < count ? 1.0f : -1.0f;
            const float *point = cloth->points[first + vertex->source % count];
            vertex->x = point[0]; vertex->y = point[1]; vertex->z = point[2];
            vertex->nx = side * point[3]; vertex->ny = side * point[4]; vertex->nz = side * point[5];
        }
    }
}

bool vf3_port_costume_draw_piece(SDL_Renderer *renderer, title_costume_view *view, unsigned costume,
    const vf3_native_fighter *fighter, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    vf3_stage_projection root, uint32_t model, const float matrix[16])
{
    vf3_fighter_piece piece;
    float joint[16];
    if (!vf3_fighter_piece_find(costume, model, &piece))
        return SDL_SetError("costume %u has no piece 0x%x", costume, (unsigned)model);
    memcpy(joint, matrices[1], sizeof joint);
    memcpy(matrices[1], matrix, sizeof joint);
    const bool drawn = draw_title_slot(renderer, piece.head ? &view->head : &view->body, piece.slot,
                                       fighter, matrices, 1, root, true);
    memcpy(matrices[1], joint, sizeof joint);
    return drawn || SDL_SetError("slot %u of costume %u is empty", piece.slot, costume);
}

bool vf3_port_draw_fight_headwear(SDL_Renderer *renderer, vf3_fighter_view *head, unsigned costume,
    const vf3_native_fighter *fighter, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    vf3_stage_projection root)
{
    /* Head-relative records at 0x0c10f940, with selectors resolved against
     * the MKAO slots. The live preview keeps the accessories attached. */
    static const struct {
        uint8_t slot;
        uint16_t x, y, z;
        float offset[3];
    } parts[TITLE_COSTUME_COUNT] = {
        [16] = {31, 0x3ffc, 0, 0xc004, {0.099999994f, 0, 0.099999994f}},
        [18] = {20, 0x3ffc, 0, 0xc004, {0.024719998f, 0, 0.232659966f}},
        [19] = {23, 0x45ac, 0, 0xc004, {-0.007019999f, 0, 0.204349980f}},
        [20] = {20, 0xb8e8, 0x7ff8, 0x3ffc, {0.024169996f, 0, 0.229499966f}},
    };
    if (costume >= SDL_arraysize(parts))
        return false;
    const uint8_t slot = parts[costume].slot;
    if (!slot)
        return true;
    float parent[16], local[16];
    if (vf3_native_matrix_euler_z_y_x(parts[costume].z, parts[costume].y,
                                     parts[costume].x, local) != 0)
        return false;
    memcpy(local + 12, parts[costume].offset, sizeof parts[costume].offset);
    memcpy(parent, matrices[1], sizeof parent);
    vf3_native_matrix_multiply(parent, local, matrices[1]);
    const bool drawn = draw_title_slot(renderer, head, slot, fighter, matrices, 1, root, true);
    memcpy(matrices[1], parent, sizeof parent);
    return drawn;
}

static bool draw_title_head_parts(SDL_Renderer *renderer, vf3_fighter_view *view,
    vf3_fighter_view *body, const loaded_asset *parts, uint64_t ta, unsigned costume, const vf3_native_fighter *fighter,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], vf3_stage_projection root, bool trace)
{
    if (!parts->size)
        return true;
    const unsigned char *records = (const unsigned char *)parts->data + TITLE_HEAD_HEADER_BYTES;
    const size_t count = (parts->size - TITLE_HEAD_HEADER_BYTES) / TITLE_HEAD_RECORD_BYTES;
    size_t lo = 0, hi = count;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (vf3_title_head_word(records + mid * TITLE_HEAD_RECORD_BYTES) < ta)
            lo = mid + 1;
        else
            hi = mid;
    }
    float head[16];
    memcpy(head, matrices[1], sizeof head);
    bool drawn = true;
    for (size_t i = lo; i < count && drawn; ++i) {
        const unsigned char *record = records + i * TITLE_HEAD_RECORD_BYTES;
        if (vf3_title_head_word(record) != ta)
            break;
        const uint32_t part = vf3_title_head_word(record + 4);
        if ((part >> 16) != costume)
            continue;
        const unsigned slot = part & 0xffffu;
        for (unsigned word = 0; word < 16; ++word) {
            const uint32_t bits = vf3_title_head_word(record + 8 + word * 4);
            memcpy(&matrices[1][word], &bits, sizeof bits);
        }
        drawn = slot & TITLE_BODY_SLOT
            ? draw_title_slot(renderer, body, slot & ~TITLE_BODY_SLOT, fighter, matrices, 1, root, true)
            : draw_title_slot(renderer, view, slot, fighter, matrices, 1, root, true);
        if (trace) {
            fprintf(stderr, "title head costume=%u slot=%u", costume, slot);
            for (unsigned word = 0; word < 16; ++word)
                fprintf(stderr, " %.9g", matrices[1][word]);
            fputc('\n', stderr);
        }
    }
    memcpy(matrices[1], head, sizeof head);
    return drawn;
}

/* Retail 0x8c08dee6 indexes 0x0c0fa8c8 by costume byte, including alternates. */
/* Replace each panel's vertices with this update's simulated ones and draw its
 * chain under the captured matrix. */
static bool draw_title_cloth(SDL_Renderer *renderer, title_cloth_view *cloth,
    const loaded_asset *parts, uint64_t ta, unsigned costume, const vf3_native_fighter *fighter,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], vf3_stage_projection root)
{
    if (!cloth->node_count)
        return true;
    const unsigned char *bytes = parts->data;
    const unsigned char *found[TITLE_CLOTH_NODES] = {0};
    for (size_t offset = TITLE_CLOTH_HEADER_BYTES; offset < parts->size;
         offset += vf3_title_cloth_record_bytes(bytes + offset)) {
        const unsigned char *record = bytes + offset;
        if (vf3_title_head_word(record) > ta)
            break;
        if (vf3_title_head_word(record) != ta || vf3_title_head_word(record + 4) != costume)
            continue;
        for (unsigned i = 0; i < cloth->node_count; ++i)
            if (cloth->nodes[i].node == vf3_title_head_word(record + 12) &&
                cloth->nodes[i].count == vf3_title_head_word(record + 16))
                found[i] = record;
    }
    float row[16];
    memcpy(row, matrices[TITLE_CLOTH_ROW], sizeof row);
    bool drawn = true;
    for (unsigned i = 0; i < cloth->node_count && drawn; ++i) {
        const unsigned chain = cloth->nodes[i].chain;
        if (cloth->nodes[i].head != cloth->nodes[i].node || !found[i])
            continue;
        /* A successor's strips also index its head's vertices: update both. */
        for (uint32_t v = 0; v < cloth->view.scene.mesh_count; ++v) {
            const PolMesh *mesh = &cloth->view.scene.meshes[v];
            if (!mesh->linked || mesh->chain != chain)
                continue;
            for (uint32_t at = mesh->first_index; at < mesh->first_index + mesh->index_count; ++at) {
                PolMeshVertex *vertex = &cloth->view.scene.vertices[cloth->view.scene.indices[at]];
                for (unsigned n = 0; n < cloth->node_count; ++n) {
                    const uint32_t local = vertex->source - cloth->nodes[n].base;
                    if (cloth->nodes[n].chain != chain || !found[n] ||
                        vertex->source < cloth->nodes[n].base || local >= cloth->nodes[n].count)
                        continue;
                    float value[6];
                    for (unsigned word = 0; word < 6; ++word) {
                        const uint32_t bits = vf3_title_head_word(found[n] + TITLE_CLOTH_RECORD_BYTES +
                                                              local * 24u + word * 4u);
                        memcpy(&value[word], &bits, sizeof bits);
                    }
                    vertex->x = value[0]; vertex->y = value[1]; vertex->z = value[2];
                    vertex->nx = value[3]; vertex->ny = value[4]; vertex->nz = value[5];
                }
            }
        }
        for (unsigned word = 0; word < 16; ++word) {
            const uint32_t bits = vf3_title_head_word(found[i] + 20 + word * 4);
            memcpy(&matrices[TITLE_CLOTH_ROW][word], &bits, sizeof bits);
        }
        for (uint32_t m = 0; m < cloth->view.scene.mesh_count && drawn; ++m) {
            const PolMesh *mesh = &cloth->view.scene.meshes[m];
            if (mesh->linked && mesh->chain == chain)
                drawn = vf3_fighter_view_draw_attachment_mesh(renderer, &cloth->view, fighter, m,
                    matrices, NULL, TITLE_CLOTH_ROW, NULL, root.x, root.y, root.scale) == 0;
        }
    }
    memcpy(matrices[TITLE_CLOTH_ROW], row, sizeof row);
    return drawn;
}

bool vf3_port_costume_draw_hands(SDL_Renderer *renderer, vf3_fighter_view *body,
    const vf3_native_fighter *fighter, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    vf3_stage_projection root, const vf3_native_hand_blend hands[2])
{
    if (fighter->fighter_kind == TITLE_DURAL_KIND)
        return true; /* no hand models */
    const vf3_native_hand_geometry *geometry = vf3_native_title_hand_geometry(fighter->fighter_kind);
    for (unsigned side = 0; side < 2; ++side) {
        vf3_native_finger_turns turns[VF3_NATIVE_HAND_FINGERS];
        for (unsigned finger = 0; finger < VF3_NATIVE_HAND_FINGERS; ++finger) {
            const int16_t *row = hands[side].current + finger * 5;
            turns[finger] = (vf3_native_finger_turns){row[0], row[1], row[2], row[3], row[4]};
        }
        const unsigned wrist = 5 + 4 * side;
        float parent[16], parts[VF3_NATIVE_HAND_PARTS][16];
        memcpy(parent, matrices[wrist], sizeof parent);
        vf3_native_hand_matrices(parent, geometry, turns, side != 0, parts);
        bool drawn = true;
        for (unsigned part = 0; part < VF3_NATIVE_HAND_PARTS; ++part) {
            memcpy(matrices[wrist], parts[part], sizeof matrices[wrist]);
            if (!draw_title_slot(renderer, body, 1 + side * VF3_NATIVE_HAND_PARTS + part,
                                 fighter, matrices, wrist, root, true)) {
                drawn = false;
                break;
            }
        }
        memcpy(matrices[wrist], parent, sizeof parent);
        if (!drawn)
            return false;
    }
    return true;
}

static bool select_title_clip(const title_cast *cast, const MtFile *mt,
                              uint16_t request, bool placement, title_clip *clip)
{
    const uint16_t motion = request & 0x1fffu;
    title_clip next = { .motion = motion };
    if (vf3_native_motion_load(mt, motion, 0, &next.view, &next.stream) != 0 ||
        !next.view.initial_cycle)
        return false;

    next.stream.cycle = next.view.initial_cycle;
    next.post.cycle = next.stream.cycle;
    next.post.stage_flags = 0x10000000u;
    memcpy(next.post.quantized, clip->post.quantized, sizeof next.post.quantized);
    /* 0x0c0ad2a2 toggles for the outgoing motion and the mirrored request. */
    next.request_flip = (request & 0x8000u) != 0;
    next.reflected = !placement && (clip->reflected != clip->request_flip);
    next.reflected = next.reflected != next.request_flip;
    const loaded_asset *head = &cast->motion_events;
    mt_head_open(head->data, head->size, motion, &next.initial_events);
    mt_head_initial_link(head->data, head->size, motion, &next.successor);
    next.events = next.initial_events;
    MtHeadMotionInfo info;
    if (mt_head_motion_info(head->data, head->size, motion, &info)) {
        /* Frame-one installation in 0x0c09f276. */
        uint16_t end = placement || (info.flags & 0x3000u) ? 15 : 8;
        if (!placement && (info.flags & 0x08020000u) == 0x08020000u)
            end = 2;
        if (next.stream.cycle <= 9)
            end = next.stream.cycle;
        next.post.band_middle = end;
        const bool permits_transition = (info.flags & 0x40000u) ?
            !(info.flags & 0x80000000u) : !(info.flags & 0xc000u);
        next.transition = !placement && clip->posed && permits_transition && !(request & 0x6000u) &&
                          !(info.flags & 4u) && (info.flags & 0x20100u) != 0x20100u;
        if (next.transition)
            memcpy(next.previous, clip->channels, sizeof next.previous);
        /* Seed kind zero uses the costume's initial motion at frame one.
         * Other kinds use different descriptor rows. */
        if (!info.loop_seed && !(info.flags & 0x02000004u) &&
            !(request & 0x6000u) && next.stream.cycle > 9) {
            next.loop_start = next.stream.cycle < 16 ? end + 1u : next.stream.cycle - 7u;
            next.reflect_seed = next.reflected != ((info.flags & 0x400u) != 0);
        }
    }
    *clip = next;
    clip->stream.ops = clip->view.ops;
    return true;
}

static void advance_title_clip(const title_cast *cast, const MtFile *mt,
                               title_clip *clip, bool fallback_loop,
                               unsigned actor, uint16_t opponent_motion)
{
    if (clip->frame < clip->stream.cycle) {
        ++clip->frame;
        return;
    }
    /* 0x0c0ae0ec resets the timed cursor for 0x7fff. */
    if (clip->successor == 0x7fffu || fallback_loop) {
        clip->frame = 1;
        clip->events = clip->initial_events;
        clip->loop_prepared = false;
        return;
    }
    uint16_t successor = clip->successor;
    if (successor == 0x7ffeu) {
        /* 0x0c0aa610, table 0x0c102d6c. The opening checkpoints have
         * zero in the scene word at 0x0c29bcd8. */
        static const uint16_t choices[] = {
            0x17f, 0x17d, 0x177, 0x178, 0x17a, 0x17b, 0x17c, 0x177,
        };
        successor = choices[(actor + opponent_motion) & 7u];
    }
    if (successor && select_title_clip(cast, mt, successor, false, clip))
        clip->frame = 1;
}

static bool evaluate_title_clip(vf3_native_pose_workspace *workspace, const MtFile *mt,
                                title_clip *clip, uint8_t kind, uint16_t idle)
{
    clip->post.frame = clip->frame;
    clip->post.fighter_kind = kind;
    if (vf3_native_motion_eval(&clip->stream, (int32_t)clip->frame << 8, clip->channels) != 0 ||
        vf3_native_motion_postprocess(workspace, &clip->post, clip->channels) != 0 ||
        (clip->reflected && vf3_native_motion_reflect(clip->channels) != 0))
        return false;
    if (clip->transition) {
        if (!clip->posed && vf3_native_motion_align_reference(clip->channels,
                clip->channels, clip->previous) != 0)
            return false;
        if (vf3_native_motion_blend_transition(workspace, clip->frame, 0, 0,
                clip->post.band_middle, clip->previous, clip->channels) < 0)
            return false;
        if (clip->frame >= clip->post.band_middle)
            clip->transition = false;
    }
    if (clip->loop_start && clip->frame >= clip->loop_start &&
        clip->loop_start < clip->stream.cycle) {
        if (!clip->loop_prepared) {
            MtMotionView idle_view;
            vf3_native_motion_stream idle_stream;
            float seed[VF3_NATIVE_MOTION_CHANNELS];
            if (vf3_native_motion_load(mt, idle, clip->stream.cycle, &idle_view, &idle_stream) != 0 ||
                vf3_native_motion_eval(&idle_stream, 0x100, seed) != 0 ||
                (clip->reflect_seed && vf3_native_motion_reflect(seed) != 0) ||
                vf3_native_motion_prepare_loop(&clip->stream, clip->reflected, clip->channels,
                                              seed, clip->loop_end) != 0)
                return false;
            clip->loop_prepared = true;
        }
        if (vf3_native_motion_blend_loop(workspace, (uint32_t)clip->frame << 8,
                clip->loop_start, clip->stream.cycle, clip->loop_end, clip->channels) < 0)
            return false;
    }
    clip->posed = true;
    return true;
}

static bool advance_title_actor(const vf3_title_data *data, title_cast *cast,
    vf3_native_pose_workspace *workspace, unsigned actor)
{
    title_actor_state *state = &cast->actors[actor];
    const size_t pair = cast->pair;
    const unsigned tick = cast->tick;
    vf3_title_placement *placement = &state->placement;
    title_clip *clip = &state->clip;
    vf3_title_pose_sample sample;
    state->recorded_pose = vf3_title_travel_pose(&cast->travel, pair, (uint16_t)(tick + 1u),
                                                 actor, &sample);
    if (tick == state->next_placement) {
        const unsigned previous = clip->posed ? placement->costume : UINT_MAX;
        if (!vf3_title_data_placement(data, pair, actor, state->placement_row++, placement))
            return SDL_SetError("invalid placement for opening pair %zu actor %u", pair + 1, actor);
        const unsigned costume = placement->costume;
        if (costume >= SDL_arraysize(title_costumes) || !title_costumes[costume].suffix)
            return SDL_SetError("unmapped opening costume %u", costume);
        if (costume != previous) {
            *clip = (title_clip){0};
            vf3_native_title_hands_init(title_costumes[costume].kind, state->hands);
        }
        /* 0x0c0670d8 retains hands and sets the blend override to 0xff. */
        const MtFile *mt = &cast->mt[title_costumes[costume].pair];
        if (!select_title_clip(cast, mt, title_costumes[costume].idle, true, clip))
            return SDL_SetError("missing opening idle motion for %s", title_costumes[costume].suffix);
        state->next_placement = state->placement_row <
            vf3_title_data_placement_count(data, pair, actor) ?
            tick + (placement->delay_word & 0xffffu) : UINT_MAX;
    }
    const unsigned costume = placement->costume;
    const MtFile *mt = &cast->mt[title_costumes[costume].pair];
    if (state->recorded_pose) {
        clip->motion = sample.motion;
        clip->frame = sample.frame;
        clip->posed = true;
        memcpy(clip->channels, sample.channels, sizeof clip->channels);
        state->pose_flags = sample.flags;
        state->aim = sample.aim;
        for (unsigned hand = 0; hand < 2; ++hand)
            memcpy(state->hands[hand].current, sample.hand_turns[hand], sizeof sample.hand_turns[hand]);
        return true;
    }
    if (tick == state->next_cue) {
        vf3_title_actor_record command;
        uint16_t start;
        if (!vf3_title_data_actor_at(data, pair, actor, (uint16_t)tick, &command, &start))
            return SDL_SetError("invalid command for opening pair %zu actor %u", pair + 1, actor);
        /* This authored pair command installs both clips on the same update.
         * The cold actor traces at TA 285 show Akira 0x0d and Wolf 0x0e. */
        if (pair == 0 && actor == 0 && command.command == 0x0c00000du)
            cast->actors[1].reaction_request = 0x000eu;
        if ((uint16_t)command.command && title_costumes[costume].pair == pair)
            select_title_clip(cast, mt, (uint16_t)command.command, false, clip);
        state->next_cue = start + (command.delay_word & 0xffffu);
    }
    if (!pair && actor == 1) {
        /* These first-pair reactions come from actor updates rather than the
         * authored cue stream. Their ticks are measured relative to TA 149. */
        static const struct { unsigned tick; uint16_t motion; } wolf_reactions[] = {
            {135, 0x09c}, {222, 0x60f}, {268, 0x1a3},
            {289, 0x60f}, {300, 0x60f}, {362, 0x06d},
        };
        for (size_t i = 0; i < SDL_arraysize(wolf_reactions); ++i) {
            if (tick == wolf_reactions[i].tick)
                state->reaction_request = wolf_reactions[i].motion;
        }
    }
    if (state->reaction_request) {
        const uint16_t request = state->reaction_request;
        state->reaction_request = 0;
        if (!select_title_clip(cast, mt, request, false, clip))
            return SDL_SetError("missing opening reaction 0x%x", (unsigned)request);
    }
    advance_title_clip(cast, mt, clip,
        !cast->motion_events.data && clip->motion == title_costumes[costume].idle,
        actor, cast->actors[1u - actor].clip.motion);
    if (!evaluate_title_clip(workspace, mt, clip, title_costumes[costume].kind,
                             title_costumes[costume].idle))
        return SDL_SetError("cannot evaluate %s opening motion 0x%x",
                            title_costumes[costume].suffix, (unsigned)clip->motion);
    vf3_native_title_hands_step(title_costumes[costume].kind, state->hands, &clip->events,
                                clip->frame, clip->reflected);
    return true;
}

static bool advance_title_cast(const vf3_title_data *data, title_cast *cast,
    vf3_native_pose_workspace *workspace, uint16_t time)
{
    /* The opening motion dispatcher visits actor 0, then actor 1. */
    for (; cast->tick <= time; ++cast->tick)
        for (unsigned actor = 0; actor < SDL_arraysize(cast->actors); ++actor)
            if (!advance_title_actor(data, cast, workspace, actor))
                return false;
    return true;
}

bool vf3_title_sample_cast(const vf3_title_data *data, title_cast *cast,
    vf3_native_pose_workspace *workspace, size_t pair, uint16_t time)
{
    if (cast->pair > pair || (cast->pair == pair && cast->tick > (unsigned)time + 1u)) {
        memset(cast->actors, 0, sizeof cast->actors);
        cast->pair = cast->tick = 0;
    }
    while (cast->pair < pair) {
        vf3_title_pair_offsets offsets;
        if (!vf3_title_data_pair_offsets(data, cast->pair, &offsets) || offsets.duration < 2)
            return SDL_SetError("invalid opening pair duration");
        /* Camera time is one step ahead of the actor, including at the cut. */
        const uint16_t last_tick = vf3_title_travel_has_pair_poses(&cast->travel, cast->pair) ?
                                   vf3_title_travel_ticks(&cast->travel, cast->pair) - 1u :
                                   offsets.duration - 2u;
        if (!advance_title_cast(data, cast, workspace, last_tick))
            return false;
        ++cast->pair;
        cast->tick = 0;
        for (unsigned actor = 0; actor < SDL_arraysize(cast->actors); ++actor) {
            title_actor_state *next = &cast->actors[actor];
            next->placement_row = next->next_placement = next->next_cue = 0;
        }
    }
    return advance_title_cast(data, cast, workspace, time);
}

bool vf3_port_costume_draw(SDL_Renderer *renderer, title_costume_view *view,
    unsigned costume, const vf3_native_fighter *fighter,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], vf3_stage_projection root,
    uint8_t face_slot, const uint16_t eye_turns[2][2], bool eyes_submitted)
{
    size_t count = 0;
    if (vf3_fighter_view_queue_links(view->draws, &count, view->capacity,
            &view->body, matrices, NULL) != 0 ||
        vf3_fighter_view_queue_title_parts(view->draws, &count, view->capacity,
            &view->body, &view->head, title_costumes[costume].body_start, matrices, NULL) != 0 ||
        vf3_fighter_view_draw_queued(renderer, view->draws, count, fighter,
            matrices, NULL, NULL, root.x, root.y, root.scale) != 0)
        return false;
    if (title_costumes[costume].kind == TITLE_DURAL_KIND)
        return true;
    view->head.face_slot = face_slot;
    count = 0;
    return vf3_fighter_view_queue_face(view->draws, &count, view->capacity,
                &view->head, matrices, NULL) == 0 &&
        vf3_fighter_view_draw_queued(renderer, view->draws, count, fighter,
                matrices, NULL, NULL, root.x, root.y, root.scale) == 0 &&
        (!eyes_submitted || vf3_fighter_view_draw_eyes(renderer, &view->head, fighter,
                matrices, NULL, costume, eye_turns, root.x, root.y, root.scale) == 0);
}

bool vf3_title_draw_actor(SDL_Renderer *renderer, vf3_fighter_raster *raster,
    title_cast *cast, vf3_native_pose_workspace *workspace,
    const vf3_stage_camera *camera, uint16_t time, uint64_t ta, unsigned actor,
    float pose_fraction, bool trace)
{
    const title_actor_state *state = &cast->actors[actor];
    const unsigned costume = state->placement.costume;
    title_costume_view *view = &cast->costumes[costume];
    const uint8_t kind = title_costumes[costume].kind;
    float position[3], matrices[VF3_NATIVE_ATTACHMENT_COUNT][16];
    const bool positioned = cast->travel.pair_count ?
        vf3_title_travel_position(&cast->travel, cast->pair, time, actor, position) :
        vf3_stage_title_position(&cast->terrain, &state->placement, position);
    /* Wolf's 0x1a3 and 0x60f reactions have actor bit 0x20000000 set
     * at TA 427 and 445. Seven-pass uses the recorded origin as the pelvis. */
    const bool pelvis_origin = cast->travel.pair_count && !cast->pair && actor == 1 &&
        (state->clip.motion == 0x1a3u || state->clip.motion == 0x60fu);
    const uint32_t actor_flags = state->recorded_pose ? (state->pose_flags & 0x20000000u) :
                                 (pelvis_origin ? 0x20000000u : 0u);
    uint16_t yaw = state->placement.yaw;
    vf3_title_travel_yaw(&cast->travel, cast->pair, time, actor, &yaw);
    const float *channels = state->clip.channels;
    float blended[VF3_NATIVE_MOTION_CHANNELS];
    vf3_title_pose_sample next;
    float next_position[3];
    bool interpolated = false;
    /* Smooth the interactive preview between adjacent samples of the same
     * actor. Leave cuts, clip changes and pose context changes discrete. */
    if (positioned && pose_fraction > 0.0f && state->recorded_pose &&
        time < UINT16_MAX && cast->tick < state->next_placement &&
        vf3_title_travel_pose(&cast->travel, cast->pair, time + 1u, actor, &next) &&
        next.motion == state->clip.motion && next.flags == state->pose_flags &&
        next.aim.support_flags == state->aim.support_flags &&
        vf3_title_travel_position(&cast->travel, cast->pair, time + 1u, actor, next_position)) {
        vf3_native_motion_blend_channels(channels, next.channels, pose_fraction, blended);
        channels = blended;
        for (unsigned axis = 0; axis < 3; ++axis)
            position[axis] += (next_position[axis] - position[axis]) * pose_fraction;
        uint16_t next_yaw;
        if (vf3_title_travel_yaw(&cast->travel, cast->pair, time + 1u, actor, &next_yaw)) {
            const int delta = (int)((next_yaw + 0x8000u - yaw) & 0xffffu) - 0x8000;
            yaw = (uint16_t)(yaw + (int)(delta * pose_fraction));
        }
        interpolated = true;
    }
    if (!positioned || vf3_native_title_motion_pose(workspace, channels, kind, position,
                                     yaw, actor_flags, state->recorded_pose ? &state->aim : NULL,
                                     matrices) != 0)
        return SDL_SetError("cannot pose %s using opening motion 0x%x",
                            title_costumes[costume].suffix, (unsigned)state->clip.motion);
    if (trace) {
        fprintf(stderr, "title pose pair=%zu time=%u actor=%u motion=%04x frame=%u yaw=%04x "
                        "origin=(%.9g,%.9g,%.9g) pelvis=(%.9g,%.9g,%.9g) "
                        "wrist_left=(%.9g,%.9g,%.9g) wrist_right=(%.9g,%.9g,%.9g)\n",
                cast->pair + 1u, (unsigned)time, actor, (unsigned)state->clip.motion,
                (unsigned)state->clip.frame, (unsigned)yaw,
                position[0], position[1], position[2],
                matrices[0][12], matrices[0][13], matrices[0][14],
                matrices[5][12], matrices[5][13], matrices[5][14],
                matrices[9][12], matrices[9][13], matrices[9][14]);
        fprintf(stderr, "title matrices actor=%u", actor);
        for (unsigned joint = 0; joint < VF3_NATIVE_ATTACHMENT_COUNT; ++joint)
            for (unsigned word = 0; word < 16; ++word)
                fprintf(stderr, " %.9g", matrices[joint][word]);
        fputc('\n', stderr);
    }
    const vf3_stage_projection root = vf3_stage_project(camera, matrices[0][12],
                                                         matrices[0][13], matrices[0][14]);
    const vf3_native_fighter fighter = { .fighter_kind = kind, .facing = 1, .action = VF3_NATIVE_IDLE };
    unsigned face_slot = 1;
    if (cast->faces.size && ta >= TITLE_FIRST_TA) {
        const size_t rows = (cast->faces.size - TITLE_FACE_HEADER_BYTES) / TITLE_FACE_ROW_BYTES;
        const uint64_t tick = ta - TITLE_FIRST_TA;
        if (tick < rows) {
            const unsigned char *faces = cast->faces.data;
            const size_t at = TITLE_FACE_HEADER_BYTES + (size_t)tick * TITLE_FACE_ROW_BYTES + actor * 2u;
            if (faces[at] == costume)
                face_slot = faces[at + 1];
        }
    }
    if (trace)
        fprintf(stderr, "title face TA=%u actor=%u costume=%u slot=%u blend=%.3f\n",
                (unsigned)ta, actor, costume, face_slot, interpolated ? pose_fraction : 0.0f);
    uint16_t eye_turns[2][2] = {{0}};
    bool eyes_submitted = true;
    if (!vf3_title_travel_eye_turns(&cast->travel, cast->pair, time, actor, eye_turns,
                                   &eyes_submitted) && costume == 0) {
        /* Without the captured gaze track, preview Akira's TA 218 close-up turn. */
        eye_turns[0][1] = eye_turns[1][1] = 0x0645;
    }
    raster->camera = camera;
    raster->actor_scale = 1.0f;
    raster->actor_depth = root.depth;
    if (!vf3_port_costume_draw(renderer, view, costume, &fighter, matrices, root,
                               (uint8_t)face_slot, eye_turns, eyes_submitted) ||
        !draw_title_head_parts(renderer, &view->head, &view->body, &cast->head_parts, ta, costume,
                               &fighter, matrices, root, trace) ||
        !draw_title_cloth(renderer, &cast->cloth[costume], &cast->cloth_parts, ta, costume,
                          &fighter, matrices, root) ||
        !vf3_port_costume_draw_hands(renderer, &view->body, &fighter, matrices, root, state->hands))
        return SDL_SetError("cannot draw %s opening meshes", title_costumes[costume].suffix);
    return true;
}

