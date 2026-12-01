#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    /* Logical SW1..SW8 order; electrical pin mapping remains board-owned.
     * SW5 uses BUTTON_MEM_SAVE for short-select / long-save behavior.
     */
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT,
    BUTTON_MEM_SAVE, BUTTON_MEM_SET, BUTTON_HEATER, BUTTON_BLINKER,
    BUTTON_COUNT
} button_id_t;

typedef struct {
    bool held[BUTTON_COUNT];
    bool pressed[BUTTON_COUNT];
    bool released[BUTTON_COUNT];
    /* While held: elapsed stable press time; on release: completed duration. */
    uint32_t duration_ms[BUTTON_COUNT];
} buttons_state_t;

void buttons_init(uint32_t debounce_ms);
/* Raw inputs are logical pressed states supplied by board_read_buttons.
 * Edges last one update. Times use unsigned wrap-safe elapsed subtraction.
 */
const buttons_state_t *buttons_update(const bool raw[BUTTON_COUNT], uint32_t now_ms);

#endif
