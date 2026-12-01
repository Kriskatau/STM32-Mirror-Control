#ifndef APP_MAIN_H
#define APP_MAIN_H

#include "mirror.h"

/* CubeMX main initializes HAL/peripherals first, then calls these functions.
 * There is no second firmware entry point and no invented board configuration.
 */
bool app_init(const mirror_limits_t *limits, uint32_t debounce_ms, uint32_t now_ms);
void app_step(uint32_t now_ms);

/* Slots use indices 0..2 (user slots 1..3); default is 0. SW5 short release
 * cycles slots, holding 2000 ms saves once. SW6 recalls the selected slot.
 * Direct selection remains available; startup positioning is still unresolved.
 */
bool app_select_memory_slot(unsigned slot);
bool app_request_position(app_mirror_position_t target);
bool app_rearm(uint32_t now_ms);

#endif
