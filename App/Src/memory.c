#include "memory.h"
#include "board.h"
#include <string.h>

static app_mirror_position_t positions[APP_STORED_POSITION_COUNT];
static bool valid[APP_STORED_POSITION_COUNT];

static void put32(uint8_t *bytes, uint32_t value)
{
    for (unsigned i = 0; i < 4U; ++i) { bytes[i] = (uint8_t)(value >> (i * 8U)); }
}

static uint32_t get32(const uint8_t *bytes)
{
    uint32_t value = 0U;
    for (unsigned i = 0; i < 4U; ++i) { value |= (uint32_t)bytes[i] << (i * 8U); }
    return value;
}

/* Small integrity checksum for NVM records, unrelated to deferred protocol CRC. */
static uint32_t checksum(const uint8_t *bytes)
{
    uint32_t value = UINT32_C(2166136261);
    for (unsigned i = 0; i < 12U; ++i) { value = (value ^ bytes[i]) * UINT32_C(16777619); }
    return value;
}

app_status_t memory_init(void)
{
    app_status_t result = APP_STATUS_OK;
    memset(valid, 0, sizeof valid);
    for (unsigned slot = 0; slot < APP_STORED_POSITION_COUNT; ++slot) {
        uint8_t record[MEMORY_RECORD_SIZE];
        app_status_t status = board_nvm_read(slot, record, sizeof record);
        if (status == APP_STATUS_NO_DATA) { continue; }
        if (status != APP_STATUS_OK) { result = status; continue; }
        if (get32(record) != UINT32_C(0x4D495201) || get32(record + 12) != checksum(record)) {
            result = APP_STATUS_ERROR;
            continue;
        }
        positions[slot].x_adc = get32(record + 4);
        positions[slot].y_adc = get32(record + 8);
        valid[slot] = true;
    }
    return result;
}

bool memory_get(unsigned slot, app_mirror_position_t *position)
{
    if (slot >= APP_STORED_POSITION_COUNT || position == NULL || !valid[slot]) { return false; }
    *position = positions[slot];
    return true;
}

app_status_t memory_save(unsigned slot, app_mirror_position_t position)
{
    if (slot >= APP_STORED_POSITION_COUNT) { return APP_STATUS_INVALID_ARGUMENT; }
    uint8_t record[MEMORY_RECORD_SIZE], verify[MEMORY_RECORD_SIZE];
    put32(record, UINT32_C(0x4D495201));
    put32(record + 4, position.x_adc);
    put32(record + 8, position.y_adc);
    put32(record + 12, checksum(record));
    app_status_t status = board_nvm_write(slot, record, sizeof record);
    if (status == APP_STATUS_BUSY) { return status; }
    valid[slot] = false;
    if (status != APP_STATUS_OK) { return status; }
    if (board_nvm_read(slot, verify, sizeof verify) != APP_STATUS_OK ||
        memcmp(record, verify, sizeof record) != 0) { return APP_STATUS_ERROR; }
    positions[slot] = position;
    valid[slot] = true;
    return APP_STATUS_OK;
}
