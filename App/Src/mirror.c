#include "mirror.h"
#include <string.h>

static mirror_limits_t limits;
static app_mirror_mode_t mode;
static app_mirror_position_t target;
static app_motor_request_t output;
static fault_mask_t faults;
static bool configured, timing_motion, timing_progress, waiting_sample;
static uint32_t motion_at, progress_at, progress_position, stopped_sequence;
static app_axis_t progress_axis;
static app_motor_direction_t progress_direction;

static app_motor_request_t stop_request(void)
{
    const app_motor_request_t stop = {APP_AXIS_X, APP_MOTOR_DIRECTION_STOP, 0U};
    return stop;
}

static uint32_t distance(uint32_t a, uint32_t b)
{
    return a > b ? a - b : b - a;
}

bool mirror_init(const mirror_limits_t *new_limits)
{
    configured = diagnostics_limits_valid(new_limits);
    memset(&limits, 0, sizeof limits);
    if (configured) {
        limits = *new_limits;
    }
    mode = configured ? APP_MODE_IDLE : APP_MODE_FAULT;
    faults = configured ? 0U : FAULT_BIT(APP_FAULT_INITIALIZATION);
    output = stop_request();
    timing_motion = timing_progress = waiting_sample = false;
    return configured;
}

bool mirror_set_target(app_mirror_position_t new_target)
{
    if (!configured || mode == APP_MODE_FAULT ||
        new_target.x_adc < limits.minimum_adc[APP_AXIS_X] ||
        new_target.x_adc > limits.maximum_adc[APP_AXIS_X] ||
        new_target.y_adc < limits.minimum_adc[APP_AXIS_Y] ||
        new_target.y_adc > limits.maximum_adc[APP_AXIS_Y]) {
        return false;
    }
    target = new_target;
    mode = APP_MODE_AUTOMATIC;
    /* Keep an existing motion deadline across replacement commands. */
    waiting_sample = false;
    return true;
}

void mirror_fault(fault_mask_t new_faults)
{
    if (new_faults != 0U) {
        faults |= new_faults;
        mode = APP_MODE_FAULT;
        output = stop_request();
        timing_motion = timing_progress = waiting_sample = false;
    }
}

static bool direction_held(const buttons_state_t *buttons)
{
    return buttons->held[BUTTON_UP] || buttons->held[BUTTON_DOWN] ||
           buttons->held[BUTTON_LEFT] || buttons->held[BUTTON_RIGHT];
}

bool mirror_rearm(const buttons_state_t *buttons,
                  const diagnostics_input_t *input, uint32_t now_ms)
{
    if (!configured || mode != APP_MODE_FAULT || direction_held(buttons) ||
        diagnostics_check(input, &limits, APP_AXIS_COUNT, now_ms) != 0U) {
        return false;
    }
    faults = 0U;
    mode = APP_MODE_IDLE;
    output = stop_request();
    timing_motion = timing_progress = waiting_sample = false;
    return true;
}

app_motor_request_t mirror_update(const buttons_state_t *buttons,
                                  const diagnostics_input_t *input, uint32_t now_ms)
{
    app_axis_t previous_axis = output.direction == APP_MOTOR_DIRECTION_STOP ? APP_AXIS_COUNT : output.axis;
    mirror_fault(diagnostics_check(input, &limits, previous_axis, now_ms));
    if (mode == APP_MODE_FAULT) {
        return output;
    }
    const app_feedback_snapshot_t *fb = &input->feedback;
    const uint32_t position[APP_AXIS_COUNT] = {fb->position.x_adc, fb->position.y_adc};
    app_motor_request_t next = stop_request();
    bool x = buttons->held[BUTTON_LEFT] != buttons->held[BUTTON_RIGHT];
    bool y = buttons->held[BUTTON_UP] != buttons->held[BUTTON_DOWN];
    if (x || y) {
        mode = APP_MODE_MANUAL;
        waiting_sample = false;
        next.axis = x ? APP_AXIS_X : APP_AXIS_Y;
        bool increasing = x ? buttons->held[BUTTON_RIGHT] : buttons->held[BUTTON_UP];
        next.direction = increasing ? APP_MOTOR_DIRECTION_INCREASING_ADC : APP_MOTOR_DIRECTION_DECREASING_ADC;
        if ((increasing && position[next.axis] >= limits.maximum_adc[next.axis]) ||
            (!increasing && position[next.axis] <= limits.minimum_adc[next.axis])) {
            next.direction = APP_MOTOR_DIRECTION_STOP;
        }
    } else if (mode == APP_MODE_MANUAL) {
        mode = APP_MODE_IDLE;
    } else if (mode == APP_MODE_AUTOMATIC) {
        const uint32_t targets[APP_AXIS_COUNT] = {target.x_adc, target.y_adc};
        for (unsigned i = 0; i < APP_AXIS_COUNT; ++i) {
            if (distance(position[i], targets[i]) > APP_POSITION_TOLERANCE_ADC) {
                next.axis = (app_axis_t)i;
                next.direction = targets[i] > position[i] ? APP_MOTOR_DIRECTION_INCREASING_ADC : APP_MOTOR_DIRECTION_DECREASING_ADC;
                break;
            }
        }
        if (next.direction == APP_MOTOR_DIRECTION_STOP) {
            if (output.direction != APP_MOTOR_DIRECTION_STOP) {
                waiting_sample = true;
                stopped_sequence = fb->sequence;
            } else if (!waiting_sample || stopped_sequence != fb->sequence) {
                mode = APP_MODE_IDLE;
                waiting_sample = false;
            }
        }
    }
    if (next.direction != APP_MOTOR_DIRECTION_STOP) {
        next.duty_percent = limits.duty_percent;
        mirror_fault(diagnostics_check(input, &limits, next.axis, now_ms));
        if (mode == APP_MODE_FAULT) {
            return output;
        }
        if (!timing_motion) {
            motion_at = now_ms;
            timing_motion = true;
        }
        /* A loop-level stop precedes an axis change or reversal. The board
         * must additionally enforce the circuit's actual transition timing.
         */
        if (output.direction != APP_MOTOR_DIRECTION_STOP &&
            (output.axis != next.axis || output.direction != next.direction)) {
            next = stop_request();
            timing_progress = false;
        } else {
            bool new_direction = !timing_progress || progress_axis != next.axis || progress_direction != next.direction;
            bool progress = next.direction == APP_MOTOR_DIRECTION_INCREASING_ADC ?
                            position[next.axis] > progress_position : position[next.axis] < progress_position;
            if (new_direction || progress) {
                progress_at = now_ms;
                progress_position = position[next.axis];
                progress_axis = next.axis;
                progress_direction = next.direction;
                timing_progress = true;
            } else if ((uint32_t)(now_ms - progress_at) >= limits.progress_timeout_ms) {
                mirror_fault(FAULT_BIT(APP_FAULT_MOTION_NO_PROGRESS));
            }
        }
    } else {
        timing_progress = false;
    }
    if (mode == APP_MODE_IDLE || (mode == APP_MODE_MANUAL && next.direction == APP_MOTOR_DIRECTION_STOP)) {
        timing_motion = false;
    }
    if (timing_motion && (uint32_t)(now_ms - motion_at) >= limits.motion_timeout_ms) {
        mirror_fault(FAULT_BIT(APP_FAULT_MOTION_TIMEOUT));
    }
    if (mode != APP_MODE_FAULT) {
        output = next;
    }
    return output;
}

app_mirror_mode_t mirror_mode(void) { return mode; }
fault_mask_t mirror_faults(void) { return faults; }
