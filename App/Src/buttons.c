#include "buttons.h"
#include <string.h>

static buttons_state_t state;
static bool candidate[BUTTON_COUNT];
static uint32_t changed[BUTTON_COUNT], pressed_at[BUTTON_COUNT];
static uint32_t debounce;

void buttons_init(uint32_t debounce_ms)
{
    memset(&state, 0, sizeof state);
    memset(candidate, 0, sizeof candidate);
    memset(changed, 0, sizeof changed);
    memset(pressed_at, 0, sizeof pressed_at);
    debounce = debounce_ms;
}

const buttons_state_t *buttons_update(const bool raw[BUTTON_COUNT], uint32_t now_ms)
{
    for (unsigned i = 0; i < BUTTON_COUNT; ++i) {
        state.pressed[i] = false;
        state.released[i] = false;
        if (raw[i] != candidate[i]) {
            candidate[i] = raw[i];
            changed[i] = now_ms;
        }
        if (candidate[i] != state.held[i] &&
            (uint32_t)(now_ms - changed[i]) >= debounce) {
            state.held[i] = candidate[i];
            if (state.held[i]) {
                state.pressed[i] = true;
                pressed_at[i] = now_ms;
            } else {
                state.released[i] = true;
                state.duration_ms[i] = now_ms - pressed_at[i];
            }
        }
        if (state.held[i]) {
            state.duration_ms[i] = now_ms - pressed_at[i];
        }
    }
    return &state;
}
