#ifndef VF3_SH4_SR_H
#define VF3_SH4_SR_H

#include "fight/matrix_family.h"

#define VF3_SH4_SR_BITS 0x700083f3u

/* Commit a status update when the active GPR bank still corresponds to
 * bank_sr. During an RTE slot the visible SR can already have changed. */
int vf3_sh4_commit_sr(vf3_matrix_state *cpu, uint32_t bank_sr, uint32_t value);
int vf3_sh4_sr_bank_changes(uint32_t before, uint32_t after);

#endif
