#include "diagnostics.h"
#include <stddef.h>

bool diagnostics_limits_valid(const mirror_limits_t *limits)
{
    if (limits == NULL || limits->duty_percent == 0U ||
        limits->duty_percent > APP_PWM_PERCENT_MAX ||
        limits->feedback_max_age_ms == 0U || limits->feedback_max_age_ms >= UINT32_C(0x80000000) ||
        limits->motion_timeout_ms == 0U || limits->motion_timeout_ms >= UINT32_C(0x80000000) ||
        limits->progress_timeout_ms == 0U || limits->progress_timeout_ms >= UINT32_C(0x80000000)) {
        return false;
    }
    for (unsigned i = 0; i < APP_AXIS_COUNT; ++i) {
        if (limits->minimum_adc[i] >= limits->maximum_adc[i] ||
            limits->maximum_current_adc[i] == 0U) {
            return false;
        }
    }
    return true;
}

static fault_mask_t electrical_fault(app_diagnostic_state_t state, app_fault_id_t id)
{
    if (state == APP_DIAGNOSTIC_UNAVAILABLE || state == APP_DIAGNOSTIC_CLEAR) {
        return 0U;
    }
    return state == APP_DIAGNOSTIC_ACTIVE ? FAULT_BIT(id) : FAULT_BIT(APP_FAULT_MOTOR_DRIVER);
}

fault_mask_t diagnostics_check(const diagnostics_input_t *input,
                               const mirror_limits_t *limits,
                               app_axis_t active_axis, uint32_t now_ms)
{
    if (input == NULL || !diagnostics_limits_valid(limits)) {
        return FAULT_BIT(APP_FAULT_INITIALIZATION);
    }
    fault_mask_t faults = input->driver_ready ? 0U : FAULT_BIT(APP_FAULT_MOTOR_DRIVER);
    const app_feedback_snapshot_t *fb = &input->feedback;
    const uint32_t position[APP_AXIS_COUNT] = {fb->position.x_adc, fb->position.y_adc};
    if ((uint32_t)(now_ms - fb->timestamp_ms) > limits->feedback_max_age_ms) {
        faults |= FAULT_BIT(APP_FAULT_FEEDBACK_STALE);
    }
    for (unsigned i = 0; i < APP_AXIS_COUNT; ++i) {
        if (fb->position_validity[i] != APP_MEASUREMENT_VALID) {
            faults |= FAULT_BIT(APP_FAULT_FEEDBACK_INVALID);
        } else if (position[i] < limits->minimum_adc[i] || position[i] > limits->maximum_adc[i]) {
            faults |= FAULT_BIT(APP_FAULT_POSITION_IMPLAUSIBLE);
        }
        if (fb->motor_current[i].validity == APP_MEASUREMENT_VALID) {
            if (fb->motor_current[i].value_adc > limits->maximum_current_adc[i]) {
                faults |= FAULT_BIT(APP_FAULT_MOTOR_OVERCURRENT);
            }
        } else if (active_axis == (app_axis_t)i) {
            faults |= FAULT_BIT(APP_FAULT_FEEDBACK_INVALID);
        }
        const app_electrical_diagnostics_t *d = &input->electrical[i];
        faults |= electrical_fault(d->short_to_ground, APP_FAULT_SHORT_TO_GROUND);
        faults |= electrical_fault(d->short_to_battery, APP_FAULT_SHORT_TO_BATTERY);
        faults |= electrical_fault(d->open_circuit, APP_FAULT_OPEN_CIRCUIT);
    }
    return faults;
}
