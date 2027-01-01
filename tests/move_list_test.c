/* The move list of the disc against the names kept in move_names.c.
 *
 *   move_list_test extract/gamedata
 *
 * Every named motion has to be one its fighter's scripts ask for.  A motion
 * that hits or throws and has no name is only reported. */
#include <stdio.h>
#include <stdlib.h>

#include "retail/combos.h"
#include "retail/move_list.h"

static void *read_file(const char *directory, const char *name, size_t *size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", directory, name);
    FILE *file = fopen(path, "rb");
    long length = 0;
    void *data = NULL;
    if (file && !fseek(file, 0, SEEK_END) && (length = ftell(file)) > 0 &&
        !fseek(file, 0, SEEK_SET) && (data = malloc((size_t)length)) &&
        fread(data, 1, (size_t)length, file) == (size_t)length)
        *size = (size_t)length;
    if (file) fclose(file);
    return data;
}

int main(int argc, char **argv)
{
    static vf3_move moves[256], ways[4];
    const char *directory = argc > 1 ? argv[1] : "extract/gamedata";
    size_t program_size = 0, mothead_size = 0;
    void *program = read_file(directory, "1ST_READ.BIN", &program_size);
    void *mothead = read_file(directory, "MOTHEAD.BIN", &mothead_size);
    int failures = 0, total = 0;
    if (!program_size || !mothead_size) {
        fprintf(stderr, "move_list_test: no 1ST_READ.BIN or MOTHEAD.BIN in %s\n", directory);
        return 1;
    }
    for (unsigned fighter = 0; fighter < 13; ++fighter) {
        const int count = vf3_move_list(program, program_size, mothead, mothead_size, fighter,
                                        moves, 256);
        int named = 0;
        for (int i = 0; i < count; ++i) named += vf3_move_name(fighter, moves[i].motion) != NULL;
        printf("fighter %2u: %3d moves, %3d named\n", fighter, count, named);
        failures += count < 80 || count == 256;
        total += named;
        for (unsigned motion = 1; motion < 0xC00; ++motion) {
            const char *name = vf3_move_name(fighter, (uint16_t)motion);
            if (!name) continue;
            bool listed = false;
            for (int i = 0; i < count; ++i) listed |= moves[i].motion == motion;
            if (!listed && vf3_move_ways(program, program_size, mothead, mothead_size, fighter,
                                         (uint16_t)motion, ways, 4) < 1) {
                printf("  \"%s\" names motion %03X, which the disc does not give this fighter\n",
                       name, motion);
                ++failures;
            }
        }
    }
    /* The combos are made of listed moves. */
    for (unsigned fighter = 0; fighter < 13; ++fighter) {
        int combos;
        const vf3_combo *combo = vf3_combos(fighter, &combos);
        const int count = vf3_move_list(program, program_size, mothead, mothead_size, fighter,
                                        moves, 256);
        failures += combos < 1;
        for (int i = 0; i < combos; ++i)
            for (unsigned l = 0; l < VF3_COMBO_LINKS && combo[i].links[l]; ++l) {
                bool listed = false;
                for (int m = 0; m < count; ++m) listed |= moves[m].motion == combo[i].links[l];
                failures += !listed;
            }
    }
    printf("move_list_test: %s, %d moves named\n", failures ? "FAIL" : "pass", total);
    free(program);
    free(mothead);
    return failures != 0;
}
