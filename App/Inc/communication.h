#ifndef COMMUNICATION_H
#define COMMUNICATION_H

#include <stddef.h>
#include "diagnostics.h"

#define COMMUNICATION_LINE_SIZE 96U
#define COMMUNICATION_TELEMETRY_SIZE 160U

typedef enum { COMMAND_MIRROR, COMMAND_BLINKER } command_type_t;
typedef struct {
    command_type_t type;
    app_mirror_position_t target;
    uint32_t pwm_percent, on_ms, off_ms;
} communication_command_t;

void communication_init(uint32_t now_ms);
/* After RX data loss, discard through the next LF without resetting telemetry. */
void communication_discard_line(void);
/* One byte per call. OK produces one command; NO_DATA means incomplete line;
 * INVALID_ARGUMENT means a discarded line. Commands require CRLF. CRC/ACNT
 * fields remain numeric placeholders and are not validated as bonus features.
 */
app_status_t communication_receive(char byte, communication_command_t *command);
bool communication_telemetry_due(uint32_t now_ms);
void communication_telemetry_sent(uint32_t now_ms);
/* ERROR_CNT is the number of distinct IDs in faults; empty list emits only
 * Y,X,0 followed by CRLF. Four digits is minimum width, never truncation.
 * Returns bytes excluding NUL, or zero when capacity is insufficient.
 */
size_t communication_format(char *buffer, size_t capacity,
                            app_mirror_position_t position, fault_mask_t faults);

#endif
