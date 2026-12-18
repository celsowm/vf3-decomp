#ifndef VF3_NATIVE_PORT_MOVES_H
#define VF3_NATIVE_PORT_MOVES_H

#include "motion_pose.h"

typedef struct {
    struct vf3_port_move_row *rows;
    vf3_native_preview_command *commands[2];
} vf3_port_moves;

bool vf3_port_moves_load(vf3_port_moves *moves, vf3_native_fight *fight,
                         const MtFile *motions, const vf3_native_motion_bank *bank, const char *path);
void vf3_port_moves_free(vf3_port_moves *moves);

#endif
