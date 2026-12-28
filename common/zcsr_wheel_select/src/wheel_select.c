#include "zcsr_wheel_select.h"

#include <string.h>

static const float ZCSR_WHEEL_TWO_PI = 6.28318530717958647692f;

/* Reduce an angle to [0, 2*PI). NaN and out-of-range magnitudes are clamped
 * to the top sector instead of crashing.
 * 把角度归约到 [0, 2*PI)。NaN 与越界幅值钳制到顶部扇区，不崩溃。 */
static float normalize_two_pi(float angle)
{
    if (!(angle >= -1.0e9f) || !(angle <= 1.0e9f)) {
        return 0.0f;
    }
    while (angle < 0.0f) {
        angle += ZCSR_WHEEL_TWO_PI;
    }
    while (angle >= ZCSR_WHEEL_TWO_PI) {
        angle -= ZCSR_WHEEL_TWO_PI;
    }
    return angle;
}

static void clear_sectors(zcsr_wheel_select* wheel)
{
    memset(wheel->sectors, 0, sizeof(wheel->sectors));
}

void zcsr_wheel_init(zcsr_wheel_select* wheel)
{
    if (wheel == 0) {
        return;
    }
    memset(wheel, 0, sizeof(*wheel));
}

zcsr_wheel_result zcsr_wheel_open(zcsr_wheel_select* wheel, uint32_t sector_count)
{
    if (wheel == 0) {
        return ZCSR_WHEEL_ERR_INVALID_ARG;
    }
    if (wheel->state == ZCSR_WHEEL_OPEN) {
        return ZCSR_WHEEL_ERR_ALREADY_OPEN;
    }
    if (sector_count == 0u) {
        return ZCSR_WHEEL_ERR_EMPTY;
    }
    if (sector_count > ZCSR_WHEEL_SECTOR_CAP) {
        return ZCSR_WHEEL_ERR_INDEX_OOR;
    }
    clear_sectors(wheel);
    wheel->sector_count = sector_count;
    wheel->highlight = 0u;
    wheel->state = ZCSR_WHEEL_OPEN;
    return ZCSR_WHEEL_OK;
}

zcsr_wheel_result zcsr_wheel_set_entry(zcsr_wheel_select* wheel, uint32_t index, uint32_t command_id)
{
    if (wheel == 0) {
        return ZCSR_WHEEL_ERR_INVALID_ARG;
    }
    if (wheel->state != ZCSR_WHEEL_OPEN) {
        return ZCSR_WHEEL_ERR_CLOSED;
    }
    if (index >= wheel->sector_count) {
        return ZCSR_WHEEL_ERR_INDEX_OOR;
    }
    wheel->sectors[index].command_id = command_id;
    wheel->sectors[index].occupied = 1u;
    return ZCSR_WHEEL_OK;
}

zcsr_wheel_result zcsr_wheel_highlight_index(zcsr_wheel_select* wheel, uint32_t index)
{
    if (wheel == 0) {
        return ZCSR_WHEEL_ERR_INVALID_ARG;
    }
    if (wheel->state != ZCSR_WHEEL_OPEN) {
        return ZCSR_WHEEL_ERR_CLOSED;
    }
    if (wheel->sector_count == 0u) {
        return ZCSR_WHEEL_ERR_EMPTY;
    }
    wheel->highlight = index % wheel->sector_count;
    return ZCSR_WHEEL_OK;
}

zcsr_wheel_result zcsr_wheel_highlight_angle(zcsr_wheel_select* wheel, float angle_rad)
{
    float angle;
    float step;
    uint32_t sector;

    if (wheel == 0) {
        return ZCSR_WHEEL_ERR_INVALID_ARG;
    }
    if (wheel->state != ZCSR_WHEEL_OPEN) {
        return ZCSR_WHEEL_ERR_CLOSED;
    }
    if (wheel->sector_count == 0u) {
        return ZCSR_WHEEL_ERR_EMPTY;
    }
    angle = normalize_two_pi(angle_rad);
    step = ZCSR_WHEEL_TWO_PI / (float)wheel->sector_count;
    sector = (uint32_t)(angle / step);
    if (sector >= wheel->sector_count) {
        sector = wheel->sector_count - 1u;
    }
    wheel->highlight = sector;
    return ZCSR_WHEEL_OK;
}

zcsr_wheel_commit_result zcsr_wheel_commit(zcsr_wheel_select* wheel)
{
    zcsr_wheel_commit_result out;

    memset(&out, 0, sizeof(out));
    if (wheel == 0) {
        out.status = ZCSR_WHEEL_ERR_INVALID_ARG;
        return out;
    }
    if (wheel->state != ZCSR_WHEEL_OPEN) {
        out.status = ZCSR_WHEEL_ERR_CLOSED;
        return out;
    }
    if (wheel->sector_count == 0u) {
        out.status = ZCSR_WHEEL_ERR_EMPTY;
        return out;
    }
    out.status = ZCSR_WHEEL_OK;
    out.event = ZCSR_WHEEL_EVENT_SELECT;
    out.sector_index = wheel->highlight;
    out.command_id = wheel->sectors[wheel->highlight].command_id;

    /* One-shot: commit closes the wheel and drops its selection state.
     * 一次性：提交后关闭圆盘并清空选择状态。 */
    wheel->state = ZCSR_WHEEL_CLOSED;
    wheel->sector_count = 0u;
    wheel->highlight = 0u;
    clear_sectors(wheel);
    return out;
}

static zcsr_wheel_result do_close(zcsr_wheel_select* wheel)
{
    if (wheel == 0) {
        return ZCSR_WHEEL_ERR_INVALID_ARG;
    }
    wheel->state = ZCSR_WHEEL_CLOSED;
    wheel->sector_count = 0u;
    wheel->highlight = 0u;
    clear_sectors(wheel);
    return ZCSR_WHEEL_OK;
}

zcsr_wheel_result zcsr_wheel_cancel(zcsr_wheel_select* wheel)
{
    return do_close(wheel);
}

zcsr_wheel_result zcsr_wheel_close(zcsr_wheel_select* wheel)
{
    return do_close(wheel);
}

zcsr_wheel_state zcsr_wheel_state_of(const zcsr_wheel_select* wheel)
{
    if (wheel == 0) {
        return ZCSR_WHEEL_CLOSED;
    }
    return wheel->state;
}

uint32_t zcsr_wheel_highlight_of(const zcsr_wheel_select* wheel)
{
    if (wheel == 0) {
        return 0u;
    }
    return wheel->highlight;
}
