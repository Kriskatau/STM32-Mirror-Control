/* Synthetic host fixtures only: none of these numbers are board settings. */
#include "app_main.h"
#include "blinker.h"
#include "board.h"
#include "communication.h"
#include "memory.h"
#include "heater.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static diagnostics_input_t input;
static bool raw[BUTTON_COUNT], button_read_ok, motor_ok, blinker_ok;
static app_status_t feedback_status, write_status, serial_rx_status, serial_tx_status;
static uint8_t records[APP_STORED_POSITION_COUNT][MEMORY_RECORD_SIZE];
static bool record_present[APP_STORED_POSITION_COUNT];
static bool corrupt_write;
static app_motor_request_t applied;
static unsigned stop_calls, write_calls, tx_calls;
static app_pwm_percent_t blinker_duty;
static char rx[512], tx[COMMUNICATION_TELEMETRY_SIZE];
static size_t rx_size, rx_offset;
static bool heater_output, heater_ok;
static app_electrical_diagnostics_t heater_diagnostics;

bool board_read_buttons(bool pressed[BUTTON_COUNT])
{
    memcpy(pressed, raw, sizeof raw);
    return button_read_ok;
}
app_status_t board_read_feedback(diagnostics_input_t *out) { *out = input; return feedback_status; }
void board_stop_motors(void)
{
    ++stop_calls;
    applied.direction = APP_MOTOR_DIRECTION_STOP;
    applied.duty_percent = 0U;
}
bool board_set_motor(app_motor_request_t request, uint32_t now_ms)
{
    (void)now_ms;
    assert(request.duty_percent <= 100U);
    assert(request.axis == APP_AXIS_X || request.axis == APP_AXIS_Y);
    if (applied.direction != APP_MOTOR_DIRECTION_STOP && request.direction != APP_MOTOR_DIRECTION_STOP) {
        assert(applied.axis == request.axis && applied.direction == request.direction);
    }
    if (!motor_ok) { board_stop_motors(); return false; }
    applied = request;
    return true;
}
bool board_set_blinker(app_pwm_percent_t duty) { blinker_duty = duty; return blinker_ok; }
bool board_set_heater(bool enabled)
{
    heater_output = heater_ok && enabled;
    return heater_ok;
}
app_electrical_diagnostics_t board_read_heater_diagnostics(void) { return heater_diagnostics; }
app_status_t board_nvm_read(unsigned slot, uint8_t *record, size_t size)
{
    assert(slot < APP_STORED_POSITION_COUNT && size == MEMORY_RECORD_SIZE);
    if (!record_present[slot]) { return APP_STATUS_NO_DATA; }
    memcpy(record, records[slot], size);
    return APP_STATUS_OK;
}
app_status_t board_nvm_write(unsigned slot, const uint8_t *record, size_t size)
{
    assert(slot < APP_STORED_POSITION_COUNT && size == MEMORY_RECORD_SIZE);
    assert(applied.direction == APP_MOTOR_DIRECTION_STOP);
    ++write_calls;
    if (write_status != APP_STATUS_OK) { return write_status; }
    memcpy(records[slot], record, size);
    if (corrupt_write) { records[slot][5] ^= 1U; }
    record_present[slot] = true;
    return APP_STATUS_OK;
}
app_status_t board_serial_read(uint8_t *buffer, size_t capacity, size_t *received)
{
    *received = 0U;
    if (serial_rx_status != APP_STATUS_OK) { return serial_rx_status; }
    size_t size = rx_size - rx_offset;
    if (size == 0U) { return APP_STATUS_NO_DATA; }
    if (size > capacity) { size = capacity; }
    memcpy(buffer, rx + rx_offset, size);
    rx_offset += size;
    *received = size;
    return APP_STATUS_OK;
}
app_status_t board_serial_write(const char *buffer, size_t size)
{
    ++tx_calls;
    if (serial_tx_status != APP_STATUS_OK) { return serial_tx_status; }
    assert(size < sizeof tx);
    memcpy(tx, buffer, size);
    tx[size] = '\0';
    return APP_STATUS_OK;
}

static mirror_limits_t test_limits(void)
{
    const mirror_limits_t limits = {
        {100U, 100U}, {4000U, 4000U},
        100U, 1000U, 100U, 40U
    };
    return limits;
}

static void fresh(uint32_t now_ms, uint32_t x, uint32_t y)
{
    input.feedback.position.x_adc = x;
    input.feedback.position.y_adc = y;
    input.feedback.timestamp_ms = now_ms;
    ++input.feedback.sequence;
}

static void fixture(void)
{
    memset(&input, 0, sizeof input);
    memset(raw, 0, sizeof raw);
    memset(records, 0, sizeof records);
    memset(record_present, 0, sizeof record_present);
    memset(&applied, 0, sizeof applied);
    input.driver_ready = true;
    for (unsigned i = 0; i < APP_AXIS_COUNT; ++i) {
        input.feedback.position_validity[i] = APP_MEASUREMENT_VALID;
        /* Match final hardware: these fields do not contain measurements. */
        input.feedback.motor_current[i].validity = APP_MEASUREMENT_UNAVAILABLE;
    }
    button_read_ok = motor_ok = blinker_ok = true;
    heater_ok = true;
    heater_output = true; /* Initialization must actively command this OFF. */
    memset(&heater_diagnostics, 0, sizeof heater_diagnostics);
    feedback_status = write_status = serial_rx_status = serial_tx_status = APP_STATUS_OK;
    corrupt_write = false;
    stop_calls = write_calls = tx_calls = 0U;
    rx_size = rx_offset = 0U;
    tx[0] = '\0';
    fresh(0U, 1000U, 1000U);
}

static void queue_rx(const char *text)
{
    rx_size = strlen(text);
    assert(rx_size < sizeof rx);
    memcpy(rx, text, rx_size);
    rx_offset = 0U;
}

static app_status_t receive_line(const char *text, communication_command_t *command)
{
    app_status_t result = APP_STATUS_NO_DATA;
    for (; *text != '\0'; ++text) { result = communication_receive(*text, command); }
    return result;
}

static void test_buttons(void)
{
    bool pressed[BUTTON_COUNT] = {false};
    buttons_init(10U);
    pressed[BUTTON_UP] = true;
    assert(!buttons_update(pressed, UINT32_MAX - 5U)->held[BUTTON_UP]);
    assert(buttons_update(pressed, 4U)->pressed[BUTTON_UP]);
    const buttons_state_t *state = buttons_update(pressed, 24U);
    assert(state->held[BUTTON_UP] && !state->pressed[BUTTON_UP]);
    assert(state->duration_ms[BUTTON_UP] == 20U);
    pressed[BUTTON_UP] = false;
    assert(!buttons_update(pressed, 25U)->released[BUTTON_UP]);
    pressed[BUTTON_UP] = true; /* Release bounce. */
    assert(buttons_update(pressed, 29U)->held[BUTTON_UP]);
    pressed[BUTTON_UP] = false;
    (void)buttons_update(pressed, 30U);
    state = buttons_update(pressed, 40U);
    assert(state->released[BUTTON_UP] && !state->held[BUTTON_UP]);
    assert(state->duration_ms[BUTTON_UP] == 36U);
    puts("PASS buttons: debounce, edges, press duration, wraparound");
}

static void test_mirror(void)
{
    fixture();
    mirror_limits_t limits = test_limits();
    buttons_state_t buttons = {0};
    assert(mirror_init(&limits));
    buttons.held[BUTTON_RIGHT] = buttons.held[BUTTON_UP] = true;
    app_motor_request_t request = mirror_update(&buttons, &input, 0U);
    assert(request.axis == APP_AXIS_X && request.direction == APP_MOTOR_DIRECTION_INCREASING_ADC);
    buttons.held[BUTTON_RIGHT] = false;
    fresh(1U, 1000U, 1000U);
    assert(mirror_update(&buttons, &input, 1U).direction == APP_MOTOR_DIRECTION_STOP);
    request = mirror_update(&buttons, &input, 2U);
    assert(request.axis == APP_AXIS_Y && request.direction != APP_MOTOR_DIRECTION_STOP);
    buttons.held[BUTTON_DOWN] = true;
    assert(mirror_update(&buttons, &input, 3U).direction == APP_MOTOR_DIRECTION_STOP);
    memset(&buttons, 0, sizeof buttons);
    assert(mirror_init(&limits));
    const app_mirror_position_t target = {1500U, 2000U};
    assert(!mirror_set_target((app_mirror_position_t){99U, 1000U}));
    assert(mirror_set_target(target));
    request = mirror_update(&buttons, &input, 4U);
    assert(request.axis == APP_AXIS_X);
    fresh(5U, 1490U, 1000U); /* Exactly 10 units: X reached. */
    assert(mirror_update(&buttons, &input, 5U).direction == APP_MOTOR_DIRECTION_STOP);
    request = mirror_update(&buttons, &input, 6U);
    assert(request.axis == APP_AXIS_Y && request.direction != APP_MOTOR_DIRECTION_STOP);
    fresh(7U, 1490U, 1990U);
    assert(mirror_update(&buttons, &input, 7U).direction == APP_MOTOR_DIRECTION_STOP);
    assert(mirror_mode() == APP_MODE_AUTOMATIC);
    (void)mirror_update(&buttons, &input, 8U);
    assert(mirror_mode() == APP_MODE_AUTOMATIC); /* Await post-stop group. */
    fresh(9U, 1490U, 1990U);
    (void)mirror_update(&buttons, &input, 9U);
    assert(mirror_mode() == APP_MODE_IDLE);
    assert(mirror_set_target(target));
    buttons.held[BUTTON_LEFT] = true;
    request = mirror_update(&buttons, &input, 10U);
    assert(mirror_mode() == APP_MODE_MANUAL && request.direction == APP_MOTOR_DIRECTION_DECREASING_ADC);
    buttons.held[BUTTON_LEFT] = false;
    (void)mirror_update(&buttons, &input, 11U);
    assert(mirror_mode() == APP_MODE_IDLE); /* No automatic resume. */
    fresh(12U, 4000U, 1000U);
    buttons.held[BUTTON_RIGHT] = true;
    assert(mirror_update(&buttons, &input, 12U).direction == APP_MOTOR_DIRECTION_STOP);
    fresh(13U, 1000U, 1000U);
    (void)mirror_update(&buttons, &input, 13U);
    buttons.held[BUTTON_RIGHT] = false;
    buttons.held[BUTTON_LEFT] = true;
    assert(mirror_update(&buttons, &input, 14U).direction == APP_MOTOR_DIRECTION_STOP);
    assert(mirror_update(&buttons, &input, 15U).direction == APP_MOTOR_DIRECTION_DECREASING_ADC);
    puts("PASS mirror: arbitration, X-then-Y, tolerance, completion, cancellation, limits, reversal");
}

static void test_protection(void)
{
    fixture();
    mirror_limits_t limits = test_limits();
    buttons_state_t buttons = {0};
    buttons.held[BUTTON_RIGHT] = true;
    assert(mirror_init(&limits));
    assert(diagnostics_limits_valid(&limits)); /* No current thresholds. */
    assert(mirror_update(&buttons, &input, 0U).direction == APP_MOTOR_DIRECTION_INCREASING_ADC);
    assert(mirror_faults() == 0U);
    /* Unavailable numeric fields are irrelevant, not fabricated measurements. */
    input.feedback.motor_current[APP_AXIS_X].value_adc = UINT32_MAX;
    input.feedback.motor_current[APP_AXIS_Y].value_adc = UINT32_MAX;
    assert(diagnostics_check(&input, &limits, 1U) == 0U);
    input.driver_ready = false;
    assert(mirror_update(&buttons, &input, 1U).direction == APP_MOTOR_DIRECTION_STOP);
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_MOTOR_DRIVER));
    input.driver_ready = true;
    assert(!mirror_rearm(&buttons, &input, 2U));
    buttons.held[BUTTON_RIGHT] = false;
    assert(mirror_rearm(&buttons, &input, 3U));
    assert(mirror_mode() == APP_MODE_IDLE);
    const app_diagnostic_state_t active = APP_DIAGNOSTIC_ACTIVE;
    input.electrical[0].short_to_ground = active;
    input.electrical[1].short_to_battery = active;
    input.electrical[1].open_circuit = active;
    (void)mirror_update(&buttons, &input, 4U);
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_SHORT_TO_GROUND));
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_SHORT_TO_BATTERY));
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_OPEN_CIRCUIT));
    memset(input.electrical, 0, sizeof input.electrical);
    assert(mirror_rearm(&buttons, &input, 5U));
    (void)mirror_update(&buttons, &input, 101U);
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_FEEDBACK_STALE));
    fresh(102U, 1000U, 1000U);
    assert(mirror_rearm(&buttons, &input, 102U));
    assert(mirror_set_target((app_mirror_position_t){1500U, 1000U}));
    (void)mirror_update(&buttons, &input, 102U);
    fresh(202U, 1000U, 1000U);
    assert(mirror_update(&buttons, &input, 202U).direction == APP_MOTOR_DIRECTION_STOP);
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_MOTION_NO_PROGRESS));
    limits.motion_timeout_ms = 50U;
    assert(mirror_init(&limits));
    assert(mirror_set_target((app_mirror_position_t){1500U, 1000U}));
    fresh(UINT32_MAX - 20U, 1000U, 1000U);
    (void)mirror_update(&buttons, &input, UINT32_MAX - 20U);
    fresh(29U, 1010U, 1000U);
    (void)mirror_update(&buttons, &input, 29U);
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_MOTION_TIMEOUT));
    limits.duty_percent = 0U;
    assert(!mirror_init(&limits));
    assert(!mirror_set_target((app_mirror_position_t){1500U, 1000U}));
    limits = test_limits();
    assert(mirror_init(&limits));
    input.feedback.position_validity[APP_AXIS_Y] = APP_MEASUREMENT_INVALID;
    (void)mirror_update(&buttons, &input, 29U);
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_FEEDBACK_INVALID));
    input.feedback.position_validity[APP_AXIS_Y] = APP_MEASUREMENT_VALID;
    fresh(30U, 99U, 1000U);
    (void)mirror_update(&buttons, &input, 30U);
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_POSITION_IMPLAUSIBLE));
    fresh(31U, 1000U, 1000U);
    input.electrical[0].short_to_ground = APP_DIAGNOSTIC_INVALID;
    (void)mirror_update(&buttons, &input, 31U);
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_MOTOR_DRIVER));
    puts("PASS protection: no current sensing/thresholds, electrical faults, rearm, position validation, deadlines");
}

static void test_memory(void)
{
    fixture();
    app_mirror_position_t position;
    assert(memory_init() == APP_STATUS_OK);
    assert(!memory_get(0U, &position));
    for (unsigned i = 0; i < 3U; ++i) {
        assert(memory_save(i, (app_mirror_position_t){1000U + i, 2000U + i}) == APP_STATUS_OK);
    }
    assert(memory_init() == APP_STATUS_OK); /* Simulated restart preserves NVM. */
    for (unsigned i = 0; i < 3U; ++i) {
        assert(memory_get(i, &position));
        assert(position.x_adc == 1000U + i && position.y_adc == 2000U + i);
    }
    assert(memory_save(3U, position) == APP_STATUS_INVALID_ARGUMENT);
    write_status = APP_STATUS_BUSY;
    assert(memory_save(0U, (app_mirror_position_t){123U, 456U}) == APP_STATUS_BUSY);
    assert(memory_get(0U, &position) && position.x_adc == 1000U);
    write_status = APP_STATUS_ERROR;
    assert(memory_save(0U, position) == APP_STATUS_ERROR);
    assert(!memory_get(0U, &position));
    write_status = APP_STATUS_OK;
    corrupt_write = true;
    assert(memory_save(0U, (app_mirror_position_t){123U, 456U}) == APP_STATUS_ERROR);
    assert(memory_init() == APP_STATUS_ERROR);
    assert(!memory_get(0U, &position));
    assert(memory_get(1U, &position));
    assert(memory_get(2U, &position));
    puts("PASS memory: three slots, reload, busy/error, readback, corruption and slot isolation");
}

static void test_communication(void)
{
    communication_command_t command;
    communication_init(UINT32_MAX - 500U);
    assert(!communication_telemetry_due(498U));
    assert(communication_telemetry_due(499U));
    communication_telemetry_sent(499U);
    assert(!communication_telemetry_due(500U));
    assert(receive_line("MIR,1234,2345,0\r\n", &command) == APP_STATUS_OK);
    assert(command.target.x_adc == 2345U && command.target.y_adc == 1234U);
    assert(receive_line("TURNINDC,100,1000,0,0,99\r\n", &command) == APP_STATUS_OK);
    assert(command.type == COMMAND_BLINKER && command.off_ms == 0U);
    const char *invalid[] = {
        "MIR,1,2\r\n", "MIR,1,2,0\n", "MIR,-1,2,0\r\n",
        "MIR,4294967296,2,0\r\n", "MIR,,2,0\r\n", "MIR,1,2,0,1\r\n",
        "TURNINDC,101,0,0,0,0\r\n", "TURNINDC,10,1001,0,0,0\r\n",
        "TURNINDC,10,1,1001,0,0\r\n", "MIR,1,2,X\r\n"
    };
    for (unsigned i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        assert(receive_line(invalid[i], &command) == APP_STATUS_INVALID_ARGUMENT);
    }
    for (unsigned i = 0; i < 200U; ++i) { (void)communication_receive('a', &command); }
    assert(receive_line("\r\n", &command) == APP_STATUS_INVALID_ARGUMENT);
    assert(receive_line("MIR,1,2,0\r\n", &command) == APP_STATUS_OK);
    (void)communication_receive('\0', &command);
    assert(receive_line("MIR,1,2,0\r\n", &command) == APP_STATUS_INVALID_ARGUMENT);
    communication_discard_line();
    assert(receive_line("MIR,1,2,0\r\n", &command) == APP_STATUS_INVALID_ARGUMENT);
    assert(receive_line("MIR,1,2,0\r\n", &command) == APP_STATUS_OK);
    char buffer[COMMUNICATION_TELEMETRY_SIZE];
    app_mirror_position_t position = {2345U, 1234U};
    assert(communication_format(buffer, sizeof buffer, position, 0U) == 13U);
    assert(strcmp(buffer, "1234,2345,0\r\n") == 0);
    (void)communication_format(buffer, sizeof buffer, position, FAULT_BIT(APP_FAULT_FEEDBACK_INVALID));
    assert(strcmp(buffer, "1234,2345,1,1\r\n") == 0);
    assert(communication_format(buffer, 3U, position, 0U) == 0U);
    position.x_adc = UINT32_MAX;
    assert(communication_format(buffer, sizeof buffer, position, UINT32_MAX) > 0U);
    assert(strstr(buffer, "4294967295") != NULL);
    puts("PASS communication: commands, CRLF, numeric bounds, overflow recovery, telemetry, clock wrap");
}

static void test_blinker(void)
{
    blinker_init();
    assert(blinker_update(0U) == 0U);
    assert(blinker_configure(75U, 100U, 200U, UINT32_MAX - 49U));
    assert(blinker_update(UINT32_MAX - 49U) == 75U);
    assert(blinker_update(49U) == 75U);
    assert(blinker_update(50U) == 0U);
    assert(blinker_update(250U) == 75U);
    assert(blinker_update(9250U) == 75U); /* Skip many periods without loops. */
    assert(!blinker_configure(101U, 1U, 1U, 0U));
    assert(blinker_configure(100U, 0U, 100U, 0U));
    assert(blinker_update(100U) == 0U);
    assert(blinker_configure(100U, 100U, 0U, 0U));
    assert(blinker_update(1000U) == 100U);
    blinker_toggle();
    assert(blinker_update(1001U) == 0U);
    assert(blinker_configure(100U, 0U, 0U, 0U));
    assert(blinker_update(0U) == 0U);
    puts("PASS blinker: duty, timing, zero durations, toggle, large elapsed intervals and wraparound");
}

static void test_main(void)
{
    fixture();
    mirror_limits_t limits = test_limits();
    assert(app_init(&limits, 0U, 0U));
    assert(!app_select_memory_slot(3U));
    assert(app_select_memory_slot(1U));
    /* Gesture behavior is covered separately; seed the recalled slot here. */
    assert(memory_save(1U, input.feedback.position) == APP_STATUS_OK);
    app_step(0U);
    assert(write_calls == 1U);
    fresh(1U, 1000U, 1000U);
    app_step(1U);
    assert(write_calls == 1U);
    raw[BUTTON_MEM_SAVE] = false;
    queue_rx("MIR,1500,2000,0\r\nTURNINDC,50,100,100,0,0\r\n");
    fresh(2U, 1000U, 1000U);
    app_step(2U);
    assert(applied.axis == APP_AXIS_X && applied.direction != APP_MOTOR_DIRECTION_STOP);
    assert(blinker_duty == 50U);
    fresh(3U, 1000U, 1000U);
    app_step(3U);
    assert(write_calls == 1U && applied.direction != APP_MOTOR_DIRECTION_STOP);
    raw[BUTTON_MEM_SAVE] = false;
    input.electrical[0].short_to_ground = APP_DIAGNOSTIC_ACTIVE;
    fresh(4U, 1000U, 1000U);
    app_step(4U);
    assert(mirror_mode() == APP_MODE_FAULT && applied.direction == APP_MOTOR_DIRECTION_STOP);
    input.electrical[0].short_to_ground = APP_DIAGNOSTIC_CLEAR;
    fresh(5U, 1000U, 1000U);
    assert(app_rearm(5U));
    assert(mirror_mode() == APP_MODE_IDLE);
    raw[BUTTON_MEM_SET] = true;
    fresh(6U, 1200U, 1000U);
    app_step(6U);
    assert(applied.axis == APP_AXIS_X && applied.direction == APP_MOTOR_DIRECTION_DECREASING_ADC);
    raw[BUTTON_MEM_SET] = false;
    fresh(1000U, 1000U, 1000U);
    serial_tx_status = APP_STATUS_BUSY;
    app_step(1000U);
    assert(tx_calls == 1U);
    serial_tx_status = APP_STATUS_OK;
    fresh(1001U, 1000U, 1000U);
    app_step(1001U);
    assert(tx_calls == 2U && strstr(tx, "1000,1000,") == tx);
    fresh(1002U, 1000U, 1000U);
    app_step(1002U);
    assert(tx_calls == 2U);
    raw[BUTTON_RIGHT] = true;
    motor_ok = false;
    fresh(1003U, 1000U, 1000U);
    app_step(1003U);
    assert(mirror_mode() == APP_MODE_FAULT && applied.direction == APP_MOTOR_DIRECTION_STOP);
    assert(mirror_faults() & FAULT_BIT(APP_FAULT_MOTOR_DRIVER));
    fixture();
    assert(!app_init(NULL, 0U, 0U));
    queue_rx("MIR,1500,2000,0\r\n");
    app_step(0U);
    assert(applied.direction == APP_MOTOR_DIRECTION_STOP);
    fresh(1000U, 1000U, 1000U);
    app_step(1000U);
    assert(tx_calls == 1U && strstr(tx, ",15\r\n") != NULL);
    fixture();
    assert(app_init(&limits, 0U, 0U));
    queue_rx("MIR,1500,2000,0\r\n");
    raw[BUTTON_LEFT] = true;
    app_step(0U);
    assert(mirror_mode() == APP_MODE_MANUAL && applied.direction == APP_MOTOR_DIRECTION_DECREASING_ADC);
    raw[BUTTON_LEFT] = false;
    fresh(1U, 1000U, 1000U);
    app_step(1U);
    assert(mirror_mode() == APP_MODE_IDLE);
    feedback_status = APP_STATUS_ERROR;
    app_step(2U);
    assert(mirror_mode() == APP_MODE_FAULT && applied.direction == APP_MOTOR_DIRECTION_STOP);
    fixture();
    assert(app_init(&limits, 0U, 0U));
    serial_rx_status = APP_STATUS_ERROR;
    fresh(1000U, 1000U, 1000U);
    app_step(1000U);
    assert(tx_calls == 1U); /* RX errors must not postpone telemetry. */
    fixture();
    assert(app_init(&limits, 0U, 0U));
    button_read_ok = false;
    app_step(0U);
    assert(mirror_mode() == APP_MODE_FAULT && applied.direction == APP_MOTOR_DIRECTION_STOP);
    puts("PASS main: command integration, save gating, recall, fault shutdown, rearm, TX backpressure");
}

static void step_at(uint32_t now_ms, uint32_t x_adc)
{
    fresh(now_ms, x_adc, 1000U);
    app_step(now_ms);
}

static void test_blinker_startup(void)
{
    /* Exercise default timing without any TURNINDC command, including an
     * initialization time that would previously fall in an OFF phase.
     */
    const uint32_t start_times[] = {0U, 1750U};
    for (unsigned i = 0U; i < sizeof start_times / sizeof start_times[0]; ++i) {
        fixture();
        mirror_limits_t limits = test_limits();
        uint32_t start = start_times[i];
        assert(app_init(&limits, 0U, start));
        assert(blinker_duty == 0U);
        step_at(start, 1000U);
        assert(blinker_duty == 0U);
        raw[BUTTON_BLINKER] = true;
        step_at(start + 1U, 1000U);
        assert(blinker_duty == 100U);
        step_at(start + 500U, 1000U);
        assert(blinker_duty == 100U);
        step_at(start + 501U, 1000U);
        assert(blinker_duty == 0U);
        step_at(start + 1000U, 1000U);
        assert(blinker_duty == 0U);
        step_at(start + 1001U, 1000U);
        assert(blinker_duty == 100U);
        raw[BUTTON_BLINKER] = false;
        step_at(start + 1002U, 1000U);
        raw[BUTTON_BLINKER] = true;
        step_at(start + 1003U, 1000U);
        assert(blinker_duty == 0U);
        step_at(start + 2003U, 1000U);
        assert(blinker_duty == 0U);
        assert(rx_size == 0U);
    }
    puts("PASS blinker startup: disabled, SW8 enables defaults without PC, 500/500 timing, toggle OFF");
}

static void test_memory_buttons(void)
{
    fixture();
    mirror_limits_t limits = test_limits();
    app_mirror_position_t saved;
    assert(app_init(&limits, 0U, 0U));
    raw[BUTTON_MEM_SAVE] = true;
    step_at(0U, 1000U);
    step_at(1999U, 1000U);
    assert(write_calls == 0U);
    step_at(2000U, 1000U);
    assert(write_calls == 1U && memory_get(0U, &saved)); /* Default user slot 1. */
    step_at(2100U, 1000U);
    assert(write_calls == 1U);
    raw[BUTTON_MEM_SAVE] = false;
    step_at(2101U, 1000U);
    /* Cycle 1 -> 2 -> 3 -> 1, saving each selected slot. */
    for (unsigned slot = 1U; slot <= 3U; ++slot) {
        uint32_t start = 2200U + (slot - 1U) * 2200U;
        raw[BUTTON_MEM_SAVE] = true;
        step_at(start, 1000U);
        raw[BUTTON_MEM_SAVE] = false;
        step_at(start + 1U, 1000U);
        assert(write_calls == slot);
        raw[BUTTON_MEM_SAVE] = true;
        step_at(start + 2U, 1000U);
        step_at(start + 2002U, 1000U + slot * 100U);
        raw[BUTTON_MEM_SAVE] = false;
        step_at(start + 2003U, 1000U + slot * 100U);
        assert(write_calls == slot + 1U);
        assert(memory_get(slot % 3U, &saved));
        assert(saved.x_adc == 1000U + slot * 100U);
    }
    /* 1999 ms is short. Exactly 2000 ms on release is long even when there
     * was no loop iteration at the threshold while the button was held.
     */
    raw[BUTTON_MEM_SAVE] = true;
    step_at(9000U, 1000U);
    raw[BUTTON_MEM_SAVE] = false;
    step_at(10999U, 1000U); /* Slot 1 -> 2, no write. */
    assert(write_calls == 4U);
    raw[BUTTON_MEM_SAVE] = true;
    step_at(11000U, 1000U);
    raw[BUTTON_MEM_SAVE] = false;
    step_at(13000U, 1400U);
    assert(write_calls == 5U && memory_get(1U, &saved) && saved.x_adc == 1400U);
    raw[BUTTON_MEM_SAVE] = true;
    step_at(13010U, 1000U);
    step_at(15010U, 1500U);
    assert(write_calls == 6U && memory_get(1U, &saved) && saved.x_adc == 1500U);
    raw[BUTTON_MEM_SAVE] = false;
    step_at(15011U, 1500U);
    raw[BUTTON_MEM_SET] = true;
    step_at(15012U, 1600U);
    assert(applied.axis == APP_AXIS_X && applied.direction == APP_MOTOR_DIRECTION_DECREASING_ADC);
    raw[BUTTON_MEM_SET] = false;
    step_at(15013U, 1500U);
    step_at(15014U, 1500U);
    assert(mirror_mode() == APP_MODE_IDLE);

    /* A rejected moving save must neither queue a write nor cycle on release. */
    fixture();
    limits.motion_timeout_ms = limits.progress_timeout_ms = 5000U;
    assert(app_init(&limits, 0U, 0U));
    raw[BUTTON_RIGHT] = raw[BUTTON_MEM_SAVE] = true;
    step_at(0U, 1000U);
    step_at(2000U, 1100U);
    assert(write_calls == 0U);
    raw[BUTTON_MEM_SAVE] = false;
    step_at(2001U, 1100U);
    raw[BUTTON_RIGHT] = false;
    step_at(2002U, 1100U);
    assert(write_calls == 0U);
    raw[BUTTON_MEM_SAVE] = true;
    step_at(2003U, 1100U);
    step_at(4003U, 1100U);
    assert(write_calls == 1U && memory_get(0U, &saved));
    assert(!memory_get(1U, &saved));

    /* Wraparound long press and no repeated retry after BUSY. */
    fixture();
    assert(app_init(&limits, 0U, UINT32_MAX - 1000U));
    write_status = APP_STATUS_BUSY;
    raw[BUTTON_MEM_SAVE] = true;
    step_at(UINT32_MAX - 1000U, 1000U);
    step_at(999U, 1000U);
    assert(write_calls == 1U);
    step_at(1000U, 1000U);
    assert(write_calls == 1U);
    raw[BUTTON_MEM_SAVE] = false;
    step_at(1001U, 1000U);
    write_status = APP_STATUS_OK;
    raw[BUTTON_MEM_SAVE] = true;
    step_at(1002U, 1000U);
    step_at(3002U, 1000U);
    assert(write_calls == 2U && memory_get(0U, &saved));
    puts("PASS memory buttons: default slot, cycling, 2000 ms, one save, no long-release cycle, recall, save gating");
}

static void test_heater(void)
{
    fixture();
    mirror_limits_t limits = test_limits();
    assert(app_init(&limits, 0U, 0U));
    assert(!heater_output && !heater_faulted());
    raw[BUTTON_HEATER] = true;
    step_at(0U, 1000U);
    assert(heater_output); /* Unavailable diagnostics do not disable the feature. */
    step_at(1U, 1000U);
    assert(heater_output); /* Holding SW7 does not toggle repeatedly. */
    raw[BUTTON_HEATER] = false;
    step_at(2U, 1000U);
    raw[BUTTON_HEATER] = true;
    step_at(3U, 1000U);
    assert(!heater_output);
    raw[BUTTON_HEATER] = false;
    step_at(4U, 1000U);
    raw[BUTTON_HEATER] = true;
    step_at(5U, 1000U);
    assert(heater_output);
    assert(app_init(&limits, 0U, 6U));
    assert(!heater_output); /* Restart never restores the old ON state. */

    app_diagnostic_state_t *signals[] = {
        &heater_diagnostics.short_to_ground,
        &heater_diagnostics.short_to_battery,
        &heater_diagnostics.open_circuit
    };
    for (unsigned i = 0U; i < 3U; ++i) {
        memset(&heater_diagnostics, 0, sizeof heater_diagnostics);
        heater_init();
        heater_toggle();
        heater_update();
        assert(heater_output);
        *signals[i] = APP_DIAGNOSTIC_ACTIVE;
        heater_update();
        assert(!heater_output && heater_faulted());
        *signals[i] = APP_DIAGNOSTIC_CLEAR;
        heater_toggle();
        heater_update();
        assert(!heater_output && heater_faulted()); /* Clearing input alone cannot restart. */
    }
    heater_init();
    heater_diagnostics.open_circuit = APP_DIAGNOSTIC_INVALID;
    heater_toggle();
    heater_update();
    assert(!heater_output && heater_faulted());
    memset(&heater_diagnostics, 0, sizeof heater_diagnostics);
    heater_init();
    heater_toggle();
    heater_ok = false;
    heater_update();
    assert(!heater_output && heater_faulted());

    fixture();
    assert(app_init(&limits, 0U, 0U));
    raw[BUTTON_HEATER] = true;
    step_at(0U, 1000U);
    heater_diagnostics.short_to_ground = APP_DIAGNOSTIC_ACTIVE;
    step_at(1000U, 1000U);
    assert(!heater_output && strstr(tx, ",1,16\r\n") != NULL);
    assert(mirror_mode() == APP_MODE_IDLE); /* No unconfirmed shared-power coupling. */
    assert(blinker_configure(50U, 100U, 0U, 1000U));
    raw[BUTTON_BLINKER] = true;
    step_at(1001U, 1000U);
    assert(blinker_duty == 0U);
    step_at(1002U, 1000U);
    assert(blinker_duty == 0U);
    raw[BUTTON_BLINKER] = false;
    step_at(1003U, 1000U);
    raw[BUTTON_BLINKER] = true;
    step_at(1004U, 1000U);
    assert(blinker_duty == 50U);
    puts("PASS heater: startup OFF, SW7 toggles, diagnostics, latched shutdown, output failure, telemetry, SW8");
}

int main(void)
{
    test_buttons();
    test_mirror();
    test_protection();
    test_memory();
    test_communication();
    test_blinker();
    test_main();
    test_memory_buttons();
    test_heater();
    test_blinker_startup();
    puts("All 10 host test groups passed.");
    return 0;
}
