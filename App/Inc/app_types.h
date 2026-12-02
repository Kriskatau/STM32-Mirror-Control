#ifndef APP_TYPES_H
#define APP_TYPES_H

#include <stdint.h>

#define APP_STORED_POSITION_COUNT 3U
#define APP_POSITION_TOLERANCE_ADC 10U
#define APP_TELEMETRY_INTERVAL_MS 1000U
#define APP_PWM_PERCENT_MAX 100U

typedef enum {
    APP_AXIS_X = 0,
    APP_AXIS_Y,
    APP_AXIS_COUNT
} app_axis_t;

/* Logical direction relative to feedback, not GPIO polarity or motor wiring. */
typedef enum {
    APP_MOTOR_DIRECTION_STOP = 0,
    APP_MOTOR_DIRECTION_INCREASING_ADC,
    APP_MOTOR_DIRECTION_DECREASING_ADC
} app_motor_direction_t;

typedef enum {
    APP_MODE_IDLE = 0,
    APP_MODE_MANUAL,
    APP_MODE_AUTOMATIC,
    APP_MODE_FAULT
} app_mirror_mode_t;

/* Storage width does not specify the ADC resolution or valid travel range. */
typedef struct {
    uint32_t x_adc;
    uint32_t y_adc;
} app_mirror_position_t;

/* Logical percentage, 0..100 inclusive; not a timer compare value. */
typedef uint8_t app_pwm_percent_t;

typedef struct {
    app_axis_t axis;
    app_motor_direction_t direction;
    app_pwm_percent_t duty_percent;
} app_motor_request_t;

typedef enum {
    APP_MEASUREMENT_UNAVAILABLE = 0,
    APP_MEASUREMENT_INVALID,
    APP_MEASUREMENT_VALID
} app_measurement_validity_t;

typedef struct {
    uint32_t value_adc;
    app_measurement_validity_t validity;
} app_adc_measurement_t;

/* Publish only complete groups. Axis-indexed arrays use app_axis_t.
 * timestamp_ms is the X/Y acquisition-group capture time, modulo 2^32 ms.
 * Final hardware has no VNH CS connection: both motor_current entries must be
 * UNAVAILABLE, never fabricated VALID readings (including a guessed zero).
 * Invalid/unavailable numeric fields must not be used by control algorithms.
 */
typedef struct {
    app_mirror_position_t position;
    app_measurement_validity_t position_validity[APP_AXIS_COUNT];
    app_adc_measurement_t motor_current[APP_AXIS_COUNT];
    uint32_t timestamp_ms;
    uint32_t sequence;
} app_feedback_snapshot_t;

/* Fault IDs are also emitted by communication (see ARCHITECTURE.md).
 * Electrical faults may be reported only when supported by confirmed hardware.
 */
typedef enum {
    APP_FAULT_NONE = 0,
    APP_FAULT_FEEDBACK_INVALID,
    APP_FAULT_FEEDBACK_STALE,
    APP_FAULT_POSITION_IMPLAUSIBLE,
    APP_FAULT_TARGET_OUT_OF_RANGE,
    APP_FAULT_MOTION_NO_PROGRESS,
    APP_FAULT_MOTION_TIMEOUT,
    APP_FAULT_MOTOR_OVERCURRENT, /* Reserved ID: not detected without sensing. */
    APP_FAULT_SHORT_TO_GROUND,
    APP_FAULT_SHORT_TO_BATTERY,
    APP_FAULT_OPEN_CIRCUIT,
    APP_FAULT_MOTOR_DRIVER,
    APP_FAULT_STORAGE,
    APP_FAULT_COMMUNICATION,
    APP_FAULT_BLINKER,
    APP_FAULT_INITIALIZATION,
    APP_FAULT_HEATER
} app_fault_id_t;

/* Small common result type. BUSY means retry later without waiting. */
typedef enum {
    APP_STATUS_OK = 0,
    APP_STATUS_BUSY,
    APP_STATUS_INVALID_ARGUMENT,
    APP_STATUS_NOT_READY,
    APP_STATUS_NO_DATA,
    APP_STATUS_UNSUPPORTED,
    APP_STATUS_ERROR
} app_status_t;

/* UNAVAILABLE means unsupported; INVALID means supported but not usable now.
 * CLEAR and ACTIVE are valid diagnostic observations, not guessed diagnoses.
 */
typedef enum {
    APP_DIAGNOSTIC_UNAVAILABLE = 0,
    APP_DIAGNOSTIC_INVALID,
    APP_DIAGNOSTIC_CLEAR,
    APP_DIAGNOSTIC_ACTIVE
} app_diagnostic_state_t;

typedef struct {
    app_diagnostic_state_t short_to_ground;
    app_diagnostic_state_t short_to_battery;
    app_diagnostic_state_t open_circuit;
} app_electrical_diagnostics_t;

#endif /* APP_TYPES_H */
