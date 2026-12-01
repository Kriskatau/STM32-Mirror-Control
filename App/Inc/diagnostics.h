#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

#include <stdbool.h>
#include "app_types.h"

/* Necessary hardware/calibration inputs, with no default electrical values.
 * All time intervals must be nonzero and below 2^31 ms. Current thresholds
 * are raw current-sense ADC values, not position ADC values or amperes.
 */
typedef struct {
    uint32_t minimum_adc[APP_AXIS_COUNT];
    uint32_t maximum_adc[APP_AXIS_COUNT];
    uint32_t maximum_current_adc[APP_AXIS_COUNT];
    uint32_t feedback_max_age_ms;
    uint32_t motion_timeout_ms;
    uint32_t progress_timeout_ms;
    app_pwm_percent_t duty_percent;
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
/* active_axis == APP_AXIS_COUNT means stopped. Active-axis current validity
 * is mandatory. Unsupported electrical diagnoses remain UNAVAILABLE.
 */
fault_mask_t diagnostics_check(const diagnostics_input_t *input,
                               const mirror_limits_t *limits,
                               app_axis_t active_axis, uint32_t now_ms);

#endif
