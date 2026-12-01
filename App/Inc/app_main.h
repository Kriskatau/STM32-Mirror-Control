#ifndef APP_MAIN_H
#define APP_MAIN_H

#include "mirror.h"

/* CubeMX main initializes HAL/peripherals first, then calls these functions.
 * There is no second firmware entry point and no invented board configuration.
 * After app_init, start acquisition and keep motors stopped until a complete,
 * fresh, valid initial X/Y ADC group and usable driver status are available.
 * Only then start normal app_step execution, using the feedback clock.
 */
bool app_init(const mirror_limits_t *limits, uint32_t debounce_ms, uint32_t now_ms);
void app_step(uint32_t now_ms);

/* Slots use indices 0..2 (user slots 1..3); default is 0. SW5 short release
 * cycles slots, holding 2000 ms saves once. SW6 recalls the selected slot.
 * Direct selection remains available; startup positioning is still unresolved.
 */
bool app_select_memory_slot(unsigned slot);
bool app_request_position(app_mirror_position_t target);
/* Internal test/integration helper. Initial user recovery is to resolve the
 * fault and reset the board; no button or serial rearm command is assigned.
 */
bool app_rearm(uint32_t now_ms);

#endif
