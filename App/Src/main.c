#include "app_main.h"
#include "blinker.h"
#include "board.h"
#include "communication.h"
#include "memory.h"
#include "heater.h"
#include <string.h>

static unsigned selected_slot;
static bool initialized;
static bool started;
static buttons_state_t buttons;
static diagnostics_input_t input;
static fault_mask_t other_faults;
static mirror_limits_t configured_limits;
static app_motor_request_t last_request;
static bool memory_long_handled;

#define MEMORY_LONG_PRESS_MS 2000U

bool app_init(const mirror_limits_t *limits, uint32_t debounce_ms, uint32_t now_ms)
{
    board_stop_motors();
    other_faults = 0U;
    memset(&buttons, 0, sizeof buttons);
    memset(&input, 0, sizeof input);
    selected_slot = 0U; /* User-visible slot 1. */
    memory_long_handled = false;
    buttons_init(debounce_ms);
    communication_init(now_ms);
    blinker_init();
    heater_init();
    if (heater_faulted()) { other_faults |= FAULT_BIT(APP_FAULT_HEATER); }
    if (!board_set_blinker(0U)) { other_faults |= FAULT_BIT(APP_FAULT_BLINKER); }
    initialized = mirror_init(limits);
    started = true;
    memset(&last_request, 0, sizeof last_request);
    memset(&configured_limits, 0, sizeof configured_limits);
    if (initialized) { configured_limits = *limits; }
    if (memory_init() != APP_STATUS_OK) { other_faults |= FAULT_BIT(APP_FAULT_STORAGE); }
    return initialized;
}

bool app_select_memory_slot(unsigned slot)
{
    if (slot >= APP_STORED_POSITION_COUNT) { return false; }
    selected_slot = slot;
    return true;
}

bool app_request_position(app_mirror_position_t target)
{
    return initialized && mirror_set_target(target);
}

bool app_rearm(uint32_t now_ms)
{
    bool raw[BUTTON_COUNT];
    if (!initialized || !board_read_buttons(raw)) { return false; }
    if (raw[BUTTON_UP] || raw[BUTTON_DOWN] || raw[BUTTON_LEFT] || raw[BUTTON_RIGHT]) { return false; }
    if (board_read_feedback(&input) != APP_STATUS_OK) { return false; }
    if (!mirror_rearm(&buttons, &input, now_ms)) { return false; }
    board_stop_motors();
    last_request.direction = APP_MOTOR_DIRECTION_STOP;
    last_request.duty_percent = 0U;
    return true;
}

void app_step(uint32_t now_ms)
{
    if (!started) { board_stop_motors(); return; }
    bool raw[BUTTON_COUNT] = {false};
    if (!board_read_buttons(raw)) { mirror_fault(FAULT_BIT(APP_FAULT_INITIALIZATION)); }
    buttons = *buttons_update(raw, now_ms);
    if (board_read_feedback(&input) != APP_STATUS_OK) {
        memset(&input, 0, sizeof input);
        mirror_fault(FAULT_BIT(APP_FAULT_FEEDBACK_INVALID));
    }
    /* Supervise and stop before parsing or any storage operation. */
    app_axis_t active_axis = last_request.direction == APP_MOTOR_DIRECTION_STOP ? APP_AXIS_COUNT : last_request.axis;
    mirror_fault(diagnostics_check(&input, &configured_limits, active_axis, now_ms));
    if (mirror_mode() == APP_MODE_FAULT) { board_stop_motors(); }

    uint8_t rx[64];
    size_t received = 0U;
    app_status_t serial_status = board_serial_read(rx, sizeof rx, &received);
    if (serial_status == APP_STATUS_OK && received <= sizeof rx) {
        for (size_t i = 0; i < received; ++i) {
            communication_command_t command;
            app_status_t status = communication_receive((char)rx[i], &command);
            if (status == APP_STATUS_OK) {
                bool accepted = command.type == COMMAND_MIRROR ? app_request_position(command.target) :
                    blinker_configure(command.pwm_percent, command.on_ms, command.off_ms, now_ms);
                if (!accepted) { other_faults |= FAULT_BIT(APP_FAULT_COMMUNICATION); }
            } else if (status != APP_STATUS_NO_DATA) {
                other_faults |= FAULT_BIT(APP_FAULT_COMMUNICATION);
            }
        }
    } else if (serial_status != APP_STATUS_NO_DATA && serial_status != APP_STATUS_BUSY) {
        other_faults |= FAULT_BIT(APP_FAULT_COMMUNICATION);
        communication_discard_line();
    }

    if (buttons.pressed[BUTTON_MEM_SAVE]) { memory_long_handled = false; }
    /* Classify on held duration or release, so a sparse loop cannot turn a
     * completed long press into a short press. One save attempt per press.
     */
    bool saving = !memory_long_handled &&
        (buttons.held[BUTTON_MEM_SAVE] || buttons.released[BUTTON_MEM_SAVE]) &&
        buttons.duration_ms[BUTTON_MEM_SAVE] >= MEMORY_LONG_PRESS_MS;
    if (saving) { memory_long_handled = true; }
    if (buttons.released[BUTTON_MEM_SAVE] && !memory_long_handled) {
        selected_slot = (selected_slot + 1U) % APP_STORED_POSITION_COUNT;
    }
    if (saving) {
        /* Never save during a movement/automatic transaction. No queued saves. */
        bool directional = buttons.held[BUTTON_UP] || buttons.held[BUTTON_DOWN] ||
                           buttons.held[BUTTON_LEFT] || buttons.held[BUTTON_RIGHT];
        if (mirror_mode() == APP_MODE_IDLE && !directional && selected_slot < APP_STORED_POSITION_COUNT &&
            input.feedback.position_validity[APP_AXIS_X] == APP_MEASUREMENT_VALID &&
            input.feedback.position_validity[APP_AXIS_Y] == APP_MEASUREMENT_VALID) {
            board_stop_motors();
            app_status_t status = memory_save(selected_slot, input.feedback.position);
            if (status == APP_STATUS_OK) { other_faults &= ~FAULT_BIT(APP_FAULT_STORAGE); }
            else { other_faults |= FAULT_BIT(APP_FAULT_STORAGE); }
        } else { other_faults |= FAULT_BIT(APP_FAULT_STORAGE); }
    } else if (buttons.pressed[BUTTON_MEM_SET]) {
        app_mirror_position_t saved;
        if (!memory_get(selected_slot, &saved) || !app_request_position(saved)) {
            other_faults |= FAULT_BIT(APP_FAULT_STORAGE);
        }
    }
    app_motor_request_t request = mirror_update(&buttons, &input, now_ms);
    if (saving || mirror_mode() == APP_MODE_FAULT) {
        board_stop_motors();
        request.direction = APP_MOTOR_DIRECTION_STOP;
        request.duty_percent = 0U;
    } else if (!board_set_motor(request, now_ms)) {
        mirror_fault(FAULT_BIT(APP_FAULT_MOTOR_DRIVER));
        board_stop_motors();
        request.direction = APP_MOTOR_DIRECTION_STOP;
        request.duty_percent = 0U;
    }
    last_request = request;
    if (buttons.pressed[BUTTON_BLINKER]) { blinker_toggle(); }
    if (!board_set_blinker(blinker_update(now_ms))) { other_faults |= FAULT_BIT(APP_FAULT_BLINKER); }
    if (buttons.pressed[BUTTON_HEATER]) { heater_toggle(); }
    heater_update();
    if (heater_faulted()) { other_faults |= FAULT_BIT(APP_FAULT_HEATER); }

    if (communication_telemetry_due(now_ms)) {
        char tx[COMMUNICATION_TELEMETRY_SIZE];
        app_mirror_position_t position = input.feedback.position;
        if (input.feedback.position_validity[APP_AXIS_X] != APP_MEASUREMENT_VALID) { position.x_adc = 0U; }
        if (input.feedback.position_validity[APP_AXIS_Y] != APP_MEASUREMENT_VALID) { position.y_adc = 0U; }
        size_t length = communication_format(tx, sizeof tx, position, mirror_faults() | other_faults);
        app_status_t status = length == 0U ? APP_STATUS_ERROR : board_serial_write(tx, length);
        if (status == APP_STATUS_OK) { communication_telemetry_sent(now_ms); }
        else if (status != APP_STATUS_BUSY) { other_faults |= FAULT_BIT(APP_FAULT_COMMUNICATION); }
    }
}
