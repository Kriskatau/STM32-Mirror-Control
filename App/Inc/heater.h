#ifndef HEATER_H
#define HEATER_H

#include <stdbool.h>

/* Small extra feature; turn indicator remains the assignment accessory.
 * Init commands OFF. A supported diagnostic or output failure latches OFF
 * until initialization; toggling cannot bypass the fault.
 */
void heater_init(void);
void heater_toggle(void);
void heater_update(void);
bool heater_faulted(void);

#endif
