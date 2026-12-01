#ifndef BLINKER_H
#define BLINKER_H

#include <stdbool.h>
#include "app_types.h"

void blinker_init(void);
/* Accepted commands enable blinking and restart the ON phase. Zero ON means
 * always off; zero OFF means continuously on; both zero means off.
 */
bool blinker_configure(uint32_t pwm_percent, uint32_t on_ms, uint32_t off_ms, uint32_t now_ms);
void blinker_toggle(void);
app_pwm_percent_t blinker_update(uint32_t now_ms);

#endif
