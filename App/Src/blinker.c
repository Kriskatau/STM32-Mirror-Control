#include "blinker.h"

static app_pwm_percent_t duty;
static uint32_t on_time, off_time, phase, last_update;
static bool enabled;
static bool restart_phase;

void blinker_init(void)
{
    duty = 100U;
    on_time = off_time = 500U;
    phase = last_update = 0U;
    enabled = false;
    restart_phase = false;
}

bool blinker_configure(uint32_t pwm_percent, uint32_t on_ms, uint32_t off_ms, uint32_t now_ms)
{
    if (pwm_percent > 100U || on_ms > 1000U || off_ms > 1000U) {
        return false;
    }
    duty = (app_pwm_percent_t)pwm_percent;
    on_time = on_ms;
    off_time = off_ms;
    phase = 0U;
    last_update = now_ms;
    enabled = true;
    restart_phase = false;
    return true;
}

void blinker_toggle(void)
{
    enabled = !enabled;
    /* Enabling from SW8 starts ON even if it occurs during an old OFF phase. */
    if (enabled) {
        phase = 0U;
        restart_phase = true;
    }
}

app_pwm_percent_t blinker_update(uint32_t now_ms)
{
    uint32_t elapsed = restart_phase ? 0U : now_ms - last_update;
    restart_phase = false;
    last_update = now_ms;
    uint32_t period = on_time + off_time;
    if (period != 0U) {
        phase = (phase + elapsed % period) % period;
    }
    return enabled && on_time != 0U && phase < on_time ? duty : 0U;
}
