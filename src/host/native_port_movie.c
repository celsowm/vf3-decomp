#include "native_port_movie.h"
#include "adx.h"

#include <stdio.h>
#include <stdlib.h>

#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#define PL_MPEG_IMPLEMENTATION
#define PLM_NO_STDIO
#include "pl_mpeg.h"
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

enum { READ_BYTES = 64 * 1024, MOST_SOUND = 64 * 1024 };

struct vf3_port_movie {
    SDL_IOStream *file;
    uint64_t left;              /* bytes of the movie still in the file */
    plm_buffer_t *packs, *pictures;
    plm_demux_t *demux;
    plm_video_t *video;
    SDL_Texture *texture;
    uint8_t *pixels;
    int width, height;
    double rate;
    uint64_t shown;             /* pictures decoded */
    bool file_done;
    SDL_AudioStream *device;
    vf3_adx adx;
    bool sound_open, sound_done;
    uint8_t sound[MOST_SOUND];  /* not decoded yet */
    size_t sound_size;
    uint64_t sound_frames;      /* given to the device */
};

/* The archive keeps its files as they are, one after the other. */
static SDL_IOStream *open_entry(const vf3_asset_pack *pack, const char *name, uint64_t *size)
{
    for (uint32_t i = 0; i < pack->count; ++i) {
        const vf3_asset_entry *entry = &pack->entries[i];
        if (SDL_strcasecmp(entry->name, name)) continue;
        SDL_IOStream *file = SDL_IOFromFile(pack->path, "rb");
        if (file && SDL_SeekIO(file, (Sint64)entry->offset, SDL_IO_SEEK_SET) < 0) {
            SDL_CloseIO(file);
            file = NULL;
        }
        *size = entry->size;
        return file;
    }
    SDL_SetError("%s is not in the archive", name);
    return NULL;
}

static void load_more(plm_buffer_t *buffer, void *user)
{
    vf3_port_movie *movie = user;
    uint8_t bytes[READ_BYTES];
    const size_t want = (size_t)SDL_min(movie->left, (uint64_t)sizeof bytes);
    const size_t got = want ? SDL_ReadIO(movie->file, bytes, want) : 0;
    movie->left -= got;
    if (got) plm_buffer_write(buffer, bytes, got);
    else plm_buffer_signal_end(buffer);
}

static void decode_sound(vf3_port_movie *movie)
{
    size_t at = 0;
    if (!movie->sound_open) {
        if (!vf3_adx_open(&movie->adx, movie->sound, movie->sound_size)) return;
        movie->sound_open = true;
        at = movie->adx.header;
        const SDL_AudioSpec spec = { SDL_AUDIO_S16, (int)movie->adx.channels, (int)movie->adx.rate };
        movie->device = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (!movie->device || !SDL_ResumeAudioStreamDevice(movie->device))
            fprintf(stderr, "vf3port: the movie has no sound: %s\n", SDL_GetError());
    }
    const size_t step = (size_t)movie->adx.block * movie->adx.channels;
    for (; !movie->sound_done && at + step <= movie->sound_size; at += step) {
        int16_t samples[VF3_ADX_SAMPLES * VF3_ADX_CHANNELS];
        if (!vf3_adx_decode(&movie->adx, movie->sound + at, samples)) {
            movie->sound_done = true;
            break;
        }
        movie->sound_frames += VF3_ADX_SAMPLES;
        if (movie->device)
            SDL_PutAudioStreamData(movie->device, samples,
                                   (int)(VF3_ADX_SAMPLES * movie->adx.channels * sizeof samples[0]));
    }
    movie->sound_size -= at;
    SDL_memmove(movie->sound, movie->sound + at, movie->sound_size);
}

/* One packet of the file; false at its end. */
static bool next_packet(vf3_port_movie *movie)
{
    plm_packet_t *packet = movie->file_done ? NULL : plm_demux_decode(movie->demux);
    if (!packet) {
        if (!movie->file_done) plm_buffer_signal_end(movie->pictures);
        movie->file_done = true;
        return false;
    }
    if (packet->type == PLM_DEMUX_PACKET_VIDEO_1) {
        plm_buffer_write(movie->pictures, packet->data, packet->length);
    } else if (packet->type == PLM_DEMUX_PACKET_AUDIO_1 && !movie->sound_done &&
               packet->length <= sizeof movie->sound - movie->sound_size) {
        SDL_memcpy(movie->sound + movie->sound_size, packet->data, packet->length);
        movie->sound_size += packet->length;
        decode_sound(movie);
    }
    return true;
}

vf3_port_movie *vf3_port_movie_open(SDL_Renderer *renderer, const vf3_asset_pack *pack,
                                    const char *name)
{
    vf3_port_movie *movie = calloc(1, sizeof *movie);
    if (!movie) return NULL;
    movie->file = open_entry(pack, name, &movie->left);
    if (!movie->file) goto failed;
    movie->packs = plm_buffer_create_with_capacity(PLM_BUFFER_DEFAULT_SIZE);
    plm_buffer_set_load_callback(movie->packs, load_more, movie);
    movie->demux = plm_demux_create(movie->packs, 1);
    movie->pictures = plm_buffer_create_with_capacity(PLM_BUFFER_DEFAULT_SIZE);
    movie->video = plm_video_create_with_buffer(movie->pictures, 1);
    while (!plm_video_has_header(movie->video))
        if (!next_packet(movie)) {
            SDL_SetError("%s has no pictures", name);
            goto failed;
        }
    movie->width = plm_video_get_width(movie->video);
    movie->height = plm_video_get_height(movie->video);
    movie->rate = plm_video_get_framerate(movie->video);
    movie->pixels = malloc((size_t)movie->width * (size_t)movie->height * 4u);
    movie->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_BGRA32, SDL_TEXTUREACCESS_STREAMING,
                                       movie->width, movie->height);
    if (!movie->pixels || !movie->texture || movie->rate <= 0) goto failed;
    SDL_memset(movie->pixels, 255, (size_t)movie->width * (size_t)movie->height * 4u);
    return movie;
failed:
    vf3_port_movie_close(movie);
    return NULL;
}

void vf3_port_movie_close(vf3_port_movie *movie)
{
    if (!movie) return;
    if (movie->device) SDL_DestroyAudioStream(movie->device);
    if (movie->texture) SDL_DestroyTexture(movie->texture);
    if (movie->video) plm_video_destroy(movie->video);
    if (movie->demux) plm_demux_destroy(movie->demux);
    if (movie->file) SDL_CloseIO(movie->file);
    free(movie->pixels);
    free(movie);
}

bool vf3_port_movie_step(vf3_port_movie *movie, double seconds)
{
    const uint64_t wanted = (uint64_t)(SDL_max(seconds, 0.0) * movie->rate) + 1u;
    plm_frame_t *picture = NULL;
    /* The device must not run dry while the pictures wait for their time. */
    while (movie->device && !movie->sound_done &&
           SDL_GetAudioStreamQueued(movie->device) < (int)(movie->adx.rate * movie->adx.channels / 2u) &&
           next_packet(movie)) {}
    while (movie->shown < wanted) {
        plm_frame_t *next = plm_video_decode(movie->video);
        if (next) {
            picture = next;
            ++movie->shown;
        } else if (!next_packet(movie) && plm_video_has_ended(movie->video)) {
            return false;
        }
    }
    if (picture) {
        plm_frame_to_bgra(picture, movie->pixels, movie->width * 4);
        return SDL_UpdateTexture(movie->texture, NULL, movie->pixels, movie->width * 4);
    }
    return true;
}

double vf3_port_movie_heard(const vf3_port_movie *movie)
{
    if (!movie->device) return -1;
    const int waiting = SDL_GetAudioStreamQueued(movie->device);
    if (waiting < 0 || (movie->sound_done && !waiting)) return -1;
    const uint64_t frames = (uint64_t)waiting / (movie->adx.channels * sizeof(int16_t));
    return (double)(movie->sound_frames - SDL_min(movie->sound_frames, frames)) / movie->adx.rate;
}

bool vf3_port_movie_draw(const vf3_port_movie *movie, SDL_Renderer *renderer, int width, int height)
{
    /* The console shows it on the whole 4:3 screen. */
    const float across = (float)height * 4.0f / 3.0f;
    const SDL_FRect place = {((float)width - across) * 0.5f, 0, across, (float)height};
    return SDL_RenderTexture(renderer, movie->texture, NULL, &place);
}
