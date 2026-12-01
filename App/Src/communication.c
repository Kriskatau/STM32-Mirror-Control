#include "communication.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static char line[COMMUNICATION_LINE_SIZE];
static size_t used;
static bool overflow;
static uint32_t last_telemetry;

void communication_init(uint32_t now_ms)
{
    used = 0U;
    overflow = false;
    last_telemetry = now_ms;
}

void communication_discard_line(void)
{
    used = 0U;
    overflow = true;
}

static bool decimal(const char *text, uint32_t *value)
{
    uint32_t result = 0U;
    if (*text == '\0') {
        return false;
    }
    for (; *text != '\0'; ++text) {
        if (*text < '0' || *text > '9') {
            return false;
        }
        uint32_t digit = (uint32_t)(*text - '0');
        if (result > (UINT32_MAX - digit) / 10U) {
            return false;
        }
        result = result * 10U + digit;
    }
    *value = result;
    return true;
}

static bool parse(communication_command_t *command)
{
    char *fields[6] = {line};
    unsigned count = 1U;
    for (char *p = line; *p != '\0'; ++p) {
        if (*p == ',') {
            if (count == 6U) {
                return false;
            }
            *p = '\0';
            fields[count++] = p + 1;
        }
    }
    uint32_t values[5] = {0U};
    for (unsigned i = 1U; i < count; ++i) {
        if (!decimal(fields[i], &values[i - 1U])) {
            return false;
        }
    }
    communication_command_t parsed = {0};
    if (count == 4U && strcmp(fields[0], "MIR") == 0) {
        parsed.type = COMMAND_MIRROR;
        parsed.target.y_adc = values[0];
        parsed.target.x_adc = values[1];
    } else if (count == 6U && strcmp(fields[0], "TURNINDC") == 0 &&
               values[0] <= 100U && values[1] <= 1000U && values[2] <= 1000U) {
        parsed.type = COMMAND_BLINKER;
        parsed.pwm_percent = values[0];
        parsed.on_ms = values[1];
        parsed.off_ms = values[2];
    } else {
        return false;
    }
    *command = parsed;
    return true;
}

app_status_t communication_receive(char byte, communication_command_t *command)
{
    if (byte == '\n') {
        bool valid = !overflow && used > 0U && line[used - 1U] == '\r';
        if (valid) {
            line[used - 1U] = '\0';
            valid = parse(command);
        }
        used = 0U;
        overflow = false;
        return valid ? APP_STATUS_OK : APP_STATUS_INVALID_ARGUMENT;
    }
    if (byte == '\0' || used == sizeof line - 1U) {
        overflow = true;
    }
    if (!overflow) {
        line[used++] = byte;
    }
    return APP_STATUS_NO_DATA;
}

bool communication_telemetry_due(uint32_t now_ms)
{
    return (uint32_t)(now_ms - last_telemetry) >= APP_TELEMETRY_INTERVAL_MS;
}

void communication_telemetry_sent(uint32_t now_ms) { last_telemetry = now_ms; }

size_t communication_format(char *buffer, size_t capacity,
                            app_mirror_position_t position, fault_mask_t faults)
{
    unsigned count = 0U;
    /* Bit zero is NONE, never a reportable fault. */
    faults &= ~FAULT_BIT(APP_FAULT_NONE);
    for (unsigned i = 1U; i < 32U; ++i) {
        if ((faults & (UINT32_C(1) << i)) != 0U) { ++count; }
    }
    int n = snprintf(buffer, capacity, "%04" PRIu32 ",%04" PRIu32 ",%u",
                     position.y_adc, position.x_adc, count);
    if (n < 0 || (size_t)n >= capacity) { return 0U; }
    size_t length = (size_t)n;
    for (unsigned i = 1U; i < 32U; ++i) {
        if ((faults & (UINT32_C(1) << i)) != 0U) {
            n = snprintf(buffer + length, capacity - length, ",%u", i);
            if (n < 0 || (size_t)n >= capacity - length) { return 0U; }
            length += (size_t)n;
        }
    }
    if (capacity - length < 3U) { return 0U; }
    buffer[length++] = '\r';
    buffer[length++] = '\n';
    buffer[length] = '\0';
    return length;
}
