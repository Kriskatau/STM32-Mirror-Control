#ifndef MIRROR_H
#define MIRROR_H

#include "buttons.h"
#include "diagnostics.h"

bool mirror_init(const mirror_limits_t *limits);
bool mirror_set_target(app_mirror_position_t target);
app_motor_request_t mirror_update(const buttons_state_t *buttons,
                                  const diagnostics_input_t *input, uint32_t now_ms);
void mirror_fault(fault_mask_t faults);
/* Explicit rearm only, with current good inputs and no directional button held.
 * Does not restart a cancelled automatic target.
 */
bool mirror_rearm(const buttons_state_t *buttons,
                  const diagnostics_input_t *input, uint32_t now_ms);
app_mirror_mode_t mirror_mode(void);
fault_mask_t mirror_faults(void);

#endif
