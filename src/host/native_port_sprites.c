#include "native_port_sprites.h"
#include "pvr_texture.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PAGE_SIDE = 512, NAME_SIZE = 16, HEADER_SIZE = 16, RECT_SIZE = 36,
       RECT_BATCH = 256, MAX_TRACK_BYTES = 16 * 1024 * 1024 };

#ifdef VF3_EMBED_TITLE_SPRITES
extern const unsigned char vf3_title_sprite_track[];
extern const size_t vf3_title_sprite_track_size;
#endif

static uint32_t read_word(const unsigned char *bytes)
{
    uint32_t word;
    memcpy(&word, bytes, sizeof word);
    return SDL_Swap32LE(word);
}

static float read_float(const unsigned char *bytes)
{
    const uint32_t word = read_word(bytes);
    float value;
    memcpy(&value, &word, sizeof value);
    return value;
}

static SDL_Texture *load_page(SDL_Renderer *renderer, const vf3_asset_pack *pack, const char *name)
{
    const size_t pixels = PAGE_SIDE * PAGE_SIDE;
    const PolTextureDesc desc = { .width = PAGE_SIDE, .height = PAGE_SIDE, .raw_flags = 0x103 };
    unsigned char *packed = malloc(pixels * 2);
    uint32_t *argb = malloc(pixels * sizeof *argb);
    size_t size = 0;
    SDL_Texture *texture = NULL;
    if (packed && argb && vf3_asset_pack_read(pack, name, packed, pixels * 2, &size) == 0 &&
        size == pixels * 2 && vf3_pvr_texture_decode(packed, size, &desc, argb, pixels) == 0) {
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                    SDL_TEXTUREACCESS_STATIC, PAGE_SIDE, PAGE_SIDE);
        if (texture && (!SDL_UpdateTexture(texture, NULL, argb, PAGE_SIDE * (int)sizeof *argb) ||
                        !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE) ||
                        !SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR))) {
            SDL_DestroyTexture(texture);
            texture = NULL;
        }
    }
    free(argb);
    free(packed);
    if (!texture)
        SDL_SetError("cannot load sprite page %s", name);
    return texture;
}

static bool parse_track(vf3_port_sprites *sprites, const unsigned char *data, size_t length,
                        SDL_Renderer *renderer, const vf3_asset_pack *pack)
{
    if (length < HEADER_SIZE || memcmp(data, "VF3SPRT1", 8) != 0)
        return SDL_SetError("invalid opening sprite header");
    const uint32_t frame_count = read_word(data + 8);
    const uint32_t pages = read_word(data + 12);
    const uint64_t table_end = HEADER_SIZE + (uint64_t)pages * NAME_SIZE +
                               ((uint64_t)frame_count + 1u) * 4u;
    if (!frame_count || !pages || pages > SDL_arraysize(sprites->textures) ||
        table_end > length || (length - table_end) % RECT_SIZE)
        return SDL_SetError("invalid opening sprite table size");
    sprites->frame_count = frame_count;
    sprites->frames = data + HEADER_SIZE + pages * NAME_SIZE;
    sprites->rects = data + (size_t)table_end;
    const size_t rect_count = (length - (size_t)table_end) / RECT_SIZE;
    uint32_t last = 0;
    if (read_word(sprites->frames) != 0)
        return SDL_SetError("invalid first opening sprite offset");
    for (uint32_t frame = 1; frame <= frame_count; ++frame) {
        const uint32_t end = read_word(sprites->frames + 4u * frame);
        if (end < last || end > rect_count)
            return SDL_SetError("invalid opening sprite offset");
        last = end;
    }
    if (last != rect_count)
        return SDL_SetError("unexpected extra opening sprite rectangles");
    for (size_t i = 0; i < rect_count; ++i) {
        const unsigned char *rect = sprites->rects + i * RECT_SIZE;
        if (read_word(rect) >= pages)
            return SDL_SetError("invalid opening sprite page index");
        for (unsigned field = 1; field <= 8; ++field) {
            const float v = read_float(rect + 4u * field);
            if (!isfinite(v) || (field >= 5 && (v < 0.0f || v > 1.0f)))
                return SDL_SetError("invalid opening sprite coordinate");
        }
    }
    for (uint32_t page = 0; page < pages; ++page) {
        const char *name = (const char *)data + HEADER_SIZE + page * NAME_SIZE;
        if (!memchr(name, '\0', NAME_SIZE))
            return SDL_SetError("invalid opening sprite page name");
        sprites->textures[page] = load_page(renderer, pack, name);
        if (!sprites->textures[page])
            return false;
    }
    return true;
}

bool vf3_port_sprites_load(vf3_port_sprites *sprites, SDL_Renderer *renderer,
                           const vf3_asset_pack *pack, const char *archive)
{
#ifdef VF3_EMBED_TITLE_SPRITES
    (void)archive;
    return parse_track(sprites, vf3_title_sprite_track, vf3_title_sprite_track_size,
                       renderer, pack);
#else
    char *path = NULL;
    if (SDL_asprintf(&path, "%s.title-sprites", archive) < 0)
        return SDL_SetError("cannot allocate opening sprite path");
    FILE *file = fopen(path, "rb");
    const int open_error = file ? 0 : errno;
    SDL_free(path);
    if (open_error == ENOENT) {
        fprintf(stderr, "vf3port: opening preview has no portrait and transition track for %s\n", archive);
        return true;
    }
    if (!file)
        return SDL_SetError("cannot open the opening sprite track: %s", strerror(open_error));
    const long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool read = false;
    if (length >= HEADER_SIZE && length <= MAX_TRACK_BYTES && fseek(file, 0, SEEK_SET) == 0) {
        sprites->data = malloc((size_t)length);
        read = sprites->data && fread(sprites->data, 1, (size_t)length, file) == (size_t)length;
    }
    if (fclose(file) != 0 || !read)
        return SDL_SetError("cannot read opening sprite track for %s", archive);
    return parse_track(sprites, sprites->data, (size_t)length, renderer, pack);
#endif
}

static bool vf3_port_sprites_has_frame(const vf3_port_sprites *sprites, uint64_t frame)
{
    return frame < sprites->frame_count &&
           read_word(sprites->frames + 4u * (size_t)frame) !=
           read_word(sprites->frames + 4u * ((size_t)frame + 1u));
}

bool vf3_port_sprites_draw(const vf3_port_sprites *sprites, SDL_Renderer *renderer,
                           uint64_t frame, int width, int height)
{
    if (!vf3_port_sprites_has_frame(sprites, frame))
        return true;
    uint32_t index = read_word(sprites->frames + 4u * (size_t)frame);
    const uint32_t end = read_word(sprites->frames + 4u * ((size_t)frame + 1u));
    const float scale = (float)height / 480.0f;
    const float origin = ((float)width - 640.0f * scale) * 0.5f;
    const SDL_Rect clip = { (int)origin, 0, (int)(640.0f * scale), height };
    SDL_Rect old_clip;
    if (!SDL_GetRenderClipRect(renderer, &old_clip))
        return false;
    const bool was_clipped = SDL_RenderClipEnabled(renderer);
    if (!SDL_SetRenderClipRect(renderer, &clip))
        return false;
    bool ok = true;
    while (index < end && ok) {
        SDL_Vertex vertices[RECT_BATCH * 4];
        int indices[RECT_BATCH * 6];
        const uint32_t page = read_word(sprites->rects + (size_t)index * RECT_SIZE);
        int count = 0;
        for (; index < end && count < RECT_BATCH; ++index, ++count) {
            const unsigned char *rect = sprites->rects + (size_t)index * RECT_SIZE;
            if (read_word(rect) != page)
                break;
            const float left = origin + read_float(rect + 4) * scale;
            const float top = read_float(rect + 8) * scale;
            const float right = origin + read_float(rect + 12) * scale;
            const float bottom = read_float(rect + 16) * scale;
            const float u0 = read_float(rect + 20), v0 = read_float(rect + 24);
            const float u1 = read_float(rect + 28), v1 = read_float(rect + 32);
            const int base = 4 * count;
            vertices[base]     = (SDL_Vertex){ {left, top},     {1, 1, 1, 1}, {u0, v0} };
            vertices[base + 1] = (SDL_Vertex){ {right, top},    {1, 1, 1, 1}, {u1, v0} };
            vertices[base + 2] = (SDL_Vertex){ {right, bottom}, {1, 1, 1, 1}, {u1, v1} };
            vertices[base + 3] = (SDL_Vertex){ {left, bottom},  {1, 1, 1, 1}, {u0, v1} };
            const int corners[] = { base, base + 1, base + 2, base, base + 2, base + 3 };
            memcpy(indices + 6 * count, corners, sizeof corners);
        }
        ok = SDL_RenderGeometry(renderer, sprites->textures[page], vertices, count * 4,
                                indices, count * 6);
    }
    const bool restored = SDL_SetRenderClipRect(renderer, was_clipped ? &old_clip : NULL);
    return ok && restored;
}

void vf3_port_sprites_free(vf3_port_sprites *sprites)
{
    for (size_t i = 0; i < SDL_arraysize(sprites->textures); ++i)
        SDL_DestroyTexture(sprites->textures[i]);
    free(sprites->data);
    *sprites = (vf3_port_sprites){0};
}
