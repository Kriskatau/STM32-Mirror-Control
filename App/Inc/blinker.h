#ifndef BLINKER_H
#define BLINKER_H

#include <stdbool.h>
#include "app_types.h"

/* Defaults: 100% duty, 500 ms ON / 500 ms OFF, disabled until enabled. */
void blinker_init(void);
/* Accepted commands enable blinking and restart the ON phase. Zero ON means
 * always off; zero OFF means continuously on; both zero means off.
 */
bool blinker_configure(uint32_t pwm_percent, uint32_t on_ms, uint32_t off_ms, uint32_t now_ms);
/* Re-enabling starts a fresh ON phase at the next update. */
void blinker_toggle(void);
app_pwm_percent_t blinker_update(uint32_t now_ms);

#endif
