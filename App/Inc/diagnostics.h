#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

#include <stdbool.h>
#include "app_types.h"

/* Measured hardware inputs, with no defaults or user calibration mode.
 * All time intervals must be nonzero and below 2^31 ms. Final hardware has no
 * current sensing, so no current threshold configuration is required.
 */
typedef struct {
    uint32_t minimum_adc[APP_AXIS_COUNT];
    uint32_t maximum_adc[APP_AXIS_COUNT];
    uint32_t feedback_max_age_ms;
    uint32_t motion_timeout_ms;
    uint32_t progress_timeout_ms;
    app_pwm_percent_t duty_percent;
    /* Measured mapping: RIGHT (X) / UP (Y) increases raw ADC when true.
     * The board separately maps ADC directions to verified motor outputs.
     */
    bool positive_button_increases_adc[APP_AXIS_COUNT];
} mirror_limits_t;

typedef struct {
    app_feedback_snapshot_t feedback;
    app_electrical_diagnostics_t electrical[APP_AXIS_COUNT];
    /* True only with usable driver status and a verified shared-terminal map. */
    bool driver_ready;
} diagnostics_input_t;

typedef uint32_t fault_mask_t;
#define FAULT_BIT(id) (UINT32_C(1) << (id))

bool diagnostics_limits_valid(const mirror_limits_t *limits);
/* Current feedback is unavailable on final hardware and is not checked.
 * Position validation and supported electrical fault signals remain active.
 * Unsupported electrical diagnoses remain UNAVAILABLE.
 */
fault_mask_t diagnostics_check(const diagnostics_input_t *input,
                               const mirror_limits_t *limits,
                               uint32_t now_ms);

#endif
