#include "heater.h"
#include "board.h"

static bool enabled;
static bool fault;

void heater_init(void)
{
    enabled = false;
    fault = !board_set_heater(false);
}

void heater_toggle(void)
{
    if (!fault) { enabled = !enabled; }
}

static bool diagnostic_failed(app_diagnostic_state_t state)
{
    return state != APP_DIAGNOSTIC_UNAVAILABLE && state != APP_DIAGNOSTIC_CLEAR;
}

void heater_update(void)
{
    app_electrical_diagnostics_t diagnostics = board_read_heater_diagnostics();
    if (diagnostic_failed(diagnostics.short_to_ground) ||
        diagnostic_failed(diagnostics.short_to_battery) ||
        diagnostic_failed(diagnostics.open_circuit)) {
        fault = true;
    }
    if (fault) { enabled = false; }
    if (!board_set_heater(enabled)) {
        enabled = false;
        fault = true;
        (void)board_set_heater(false);
    }
}

bool heater_faulted(void) { return fault; }
