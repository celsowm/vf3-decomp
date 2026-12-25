/* Retail move selection for one fighter, once a frame.  docs/re/moves.md.
 *
 * 0x8C076BFA picks which command script runs (the fighter's own, or one that
 * asked to be resumed), appends the pad to the fighter's 64-entry history,
 * and replays the entries not looked at yet through the script interpreter
 * (move_script.h).  When nothing matches it asks for the walk, crouch or
 * stand motion.  The answer is the request word at +0x30 of the record. */
#ifndef VF3_NATIVE_MOVE_TASK_H
#define VF3_NATIVE_MOVE_TASK_H

#include "move_script.h"

/* env->self, env->other and the game words must describe the fighter.  The
 * game hands both fighters the same small structure, so keep one env and only
 * swap self and other between them: history_end, edge_mask, edge_test and
 * value_locked carry over as they do there.
 *
 * view_angle is the half at +30 of the block 0x0C29BBA4 points to.  Only the
 * roll direction of a fighter getting up reads it. */
void vf3_move_task(vf3_move_env *env, uint16_t view_angle);

#endif
