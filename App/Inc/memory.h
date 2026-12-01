#ifndef MIRROR_MEMORY_H
#define MIRROR_MEMORY_H

#include <stdbool.h>
#include "app_types.h"

#define MEMORY_RECORD_SIZE 16U

/* Reads/validates three small records during initialization, motors stopped. */
app_status_t memory_init(void);
bool memory_get(unsigned slot, app_mirror_position_t *position);
/* Call only with both motors stopped and usable position feedback. Backend
 * must satisfy bounded write timing; no busy-wait/retry loop is used here.
 * Encoding is explicit little endian with version marker and checksum.
 */
app_status_t memory_save(unsigned slot, app_mirror_position_t position);

#endif
