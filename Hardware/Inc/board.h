#ifndef BOARD_H
#define BOARD_H

#include <stddef.h>
#include "buttons.h"
#include "diagnostics.h"

/* Only hardware boundary. Implement these functions with STM32 HAL after
 * CubeMX/hardware confirmation. There are deliberately no placeholder pin,
 * timer, ADC or NVM settings and no weak success stubs in the application.
 */
bool board_read_buttons(bool pressed[BUTTON_COUNT]);

/* Copy one complete synchronized X/Y position acquisition group from
 * CN7-28 and CN7-30, plus supported driver diagnostics with known freshness.
 * Their X/Y assignment and STM32 ADC channel mapping still require confirmation
 * on the actual mirror. Never mix ADC cycles. timestamp_ms uses the same
 * modulo-2^32 millisecond clock as app_step. Non-OK data is not
 * usable. The final schematic omits VNH CS current feedback: set both
 * motor_current validity fields to APP_MEASUREMENT_UNAVAILABLE. Their numeric
 * fields are unused, not measured zeros. No current sampling/thresholds are
 * required and unavailable current must not inhibit movement. Report only
 * electrical faults supported by connected signals; do not infer CS-based
 * diagnoses. Other supported driver diagnostics remain required.
 */
app_status_t board_read_feedback(diagnostics_input_t *input);

/* Idempotent stop cancels pending drive and keeps BOTH motors in the verified
 * safe stop state, including shared-terminal states. Repeated stop calls must
 * not restart a transition timer. The application requests at least 250 ms
 * stopped before axis changes and direction reversals; the board must also
 * enforce that minimum from the actual application of the safe stop outputs.
 * Longer circuit-specific settling may be required after hardware verification.
 * set_motor accepts a single-axis logical request, never independent bridges.
 * It must enforce the verified output table and stop/reversal intervals via
 * elapsed-time checks, not delays; repeated requests must not restart timing.
 * False means hardware failure/unavailable; leave stopped. A STOP request
 * always cancels a transition. Hardware protection must cover loop latency.
 * Safe ADC travel limits and mapping from increasing/decreasing ADC direction
 * to physical movement remain configurable until measured. No endpoint sweep
 * or user calibration is required. No electrical output table is specified here.
 */
void board_stop_motors(void);
bool board_set_motor(app_motor_request_t request, uint32_t now_ms);
bool board_set_blinker(app_pwm_percent_t duty_percent);

/* Extra heater output. Bounded calls, no assumed pins/thresholds. A failed
 * write returns false and must leave the output OFF. Diagnostics report only
 * confirmed hardware capabilities and valid detection conditions. Unsupported
 * signals are UNAVAILABLE; supported but unusable/stale signals are INVALID.
 */
bool board_set_heater(bool enabled);
app_electrical_diagnostics_t board_read_heater_diagnostics(void);

/* Bounded, immediate record operations, called only while stopped. BUSY means
 * not started; no ownership of caller buffers is retained. OK means durable
 * write/full read completed. NO_DATA means empty slot. Bound write latency
 * against supervision/serial requirements before choosing this implementation;
 * if the NVM cannot meet them, revise this small boundary before board use.
 * Slot isolation and interrupted-write detectability require board validation.
 */
app_status_t board_nvm_read(unsigned slot, uint8_t *record, size_t size);
app_status_t board_nvm_write(unsigned slot, const uint8_t *record, size_t size);

/* Consume bounded RX bytes. BUSY/NO_DATA mean no bytes, ERROR means lost input.
 * write must copy/enqueue the entire message on OK, retain no caller pointer,
 * and return BUSY if it cannot accept it. No waits or partial transmission.
 */
app_status_t board_serial_read(uint8_t *buffer, size_t capacity, size_t *received);
app_status_t board_serial_write(const char *buffer, size_t size);

#endif
