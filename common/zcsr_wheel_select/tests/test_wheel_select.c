#include "zcsr_wheel_select.h"

#include <assert.h>

static void test_open_and_commit(void)
{
    zcsr_wheel_select wheel;
    zcsr_wheel_commit_result result;

    zcsr_wheel_init(&wheel);
    assert(zcsr_wheel_state_of(&wheel) == ZCSR_WHEEL_CLOSED);

    assert(zcsr_wheel_open(&wheel, 4u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_state_of(&wheel) == ZCSR_WHEEL_OPEN);
    assert(zcsr_wheel_highlight_of(&wheel) == 0u);

    assert(zcsr_wheel_set_entry(&wheel, 0u, 101u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_set_entry(&wheel, 1u, 102u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_set_entry(&wheel, 2u, 103u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_set_entry(&wheel, 3u, 104u) == ZCSR_WHEEL_OK);

    assert(zcsr_wheel_highlight_index(&wheel, 1u) == ZCSR_WHEEL_OK);
    result = zcsr_wheel_commit(&wheel);
    assert(result.status == ZCSR_WHEEL_OK);
    assert(result.event == ZCSR_WHEEL_EVENT_SELECT);
    assert(result.sector_index == 1u);
    assert(result.command_id == 102u);

    /* One-shot: the wheel is closed after commit. 一次性：提交后圆盘关闭。 */
    assert(zcsr_wheel_state_of(&wheel) == ZCSR_WHEEL_CLOSED);
    result = zcsr_wheel_commit(&wheel);
    assert(result.status == ZCSR_WHEEL_ERR_CLOSED);
    assert(result.event == ZCSR_WHEEL_EVENT_NONE);
}

static void test_highlight_index_wrap(void)
{
    zcsr_wheel_select wheel;

    zcsr_wheel_init(&wheel);
    assert(zcsr_wheel_open(&wheel, 5u) == ZCSR_WHEEL_OK);

    assert(zcsr_wheel_highlight_index(&wheel, 7u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_highlight_of(&wheel) == 2u);
    assert(zcsr_wheel_highlight_index(&wheel, 0u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_highlight_of(&wheel) == 0u);
}

static void test_highlight_angle(void)
{
    zcsr_wheel_select wheel;

    zcsr_wheel_init(&wheel);
    assert(zcsr_wheel_open(&wheel, 4u) == ZCSR_WHEEL_OK);

    /* Four sectors over 2*PI; each sector spans PI/2.
     * 四个扇区覆盖 2*PI，每个扇区跨度 PI/2。 */
    assert(zcsr_wheel_highlight_angle(&wheel, 0.1f) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_highlight_of(&wheel) == 0u);
    assert(zcsr_wheel_highlight_angle(&wheel, 1.6f) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_highlight_of(&wheel) == 1u);
    assert(zcsr_wheel_highlight_angle(&wheel, 3.2f) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_highlight_of(&wheel) == 2u);
    assert(zcsr_wheel_highlight_angle(&wheel, 4.8f) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_highlight_of(&wheel) == 3u);

    /* Negative angles wrap around. 负角度环绕回绕。 */
    assert(zcsr_wheel_highlight_angle(&wheel, -0.1f) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_highlight_of(&wheel) == 3u);
}

static void test_cancel_no_event(void)
{
    zcsr_wheel_select wheel;
    zcsr_wheel_commit_result result;

    zcsr_wheel_init(&wheel);
    assert(zcsr_wheel_open(&wheel, 3u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_set_entry(&wheel, 0u, 201u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_highlight_index(&wheel, 1u) == ZCSR_WHEEL_OK);

    assert(zcsr_wheel_cancel(&wheel) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_state_of(&wheel) == ZCSR_WHEEL_CLOSED);

    /* Cancel reports no select event. 取消不上报选择事件。 */
    result = zcsr_wheel_commit(&wheel);
    assert(result.status == ZCSR_WHEEL_ERR_CLOSED);
    assert(result.event == ZCSR_WHEEL_EVENT_NONE);

    /* Cancelling a closed wheel is idempotent. 关闭状态下取消是幂等的。 */
    assert(zcsr_wheel_cancel(&wheel) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_close(&wheel) == ZCSR_WHEEL_OK);
}

static void test_reopen_reuse(void)
{
    zcsr_wheel_select wheel;
    zcsr_wheel_commit_result first;
    zcsr_wheel_commit_result second;

    zcsr_wheel_init(&wheel);
    assert(zcsr_wheel_open(&wheel, 2u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_set_entry(&wheel, 0u, 301u) == ZCSR_WHEEL_OK);
    first = zcsr_wheel_commit(&wheel);
    assert(first.status == ZCSR_WHEEL_OK);
    assert(first.sector_index == 0u);
    assert(first.command_id == 301u);

    /* Reopen with a different sector count; no stale sector or highlight.
     * 以不同扇区数重新打开；无残留扇区或高亮。 */
    assert(zcsr_wheel_open(&wheel, 6u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_highlight_of(&wheel) == 0u);
    assert(zcsr_wheel_set_entry(&wheel, 5u, 305u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_highlight_index(&wheel, 5u) == ZCSR_WHEEL_OK);
    second = zcsr_wheel_commit(&wheel);
    assert(second.status == ZCSR_WHEEL_OK);
    assert(second.sector_index == 5u);
    assert(second.command_id == 305u);
}

static void test_open_bounds(void)
{
    zcsr_wheel_select wheel;

    zcsr_wheel_init(&wheel);
    assert(zcsr_wheel_open(&wheel, 0u) == ZCSR_WHEEL_ERR_EMPTY);
    assert(zcsr_wheel_open(&wheel, ZCSR_WHEEL_SECTOR_CAP + 1u) == ZCSR_WHEEL_ERR_INDEX_OOR);
    assert(zcsr_wheel_open(&wheel, ZCSR_WHEEL_SECTOR_CAP) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_open(&wheel, 4u) == ZCSR_WHEEL_ERR_ALREADY_OPEN);
}

static void test_closed_wheel_rejected(void)
{
    zcsr_wheel_select wheel;

    zcsr_wheel_init(&wheel);
    assert(zcsr_wheel_set_entry(&wheel, 0u, 1u) == ZCSR_WHEEL_ERR_CLOSED);
    assert(zcsr_wheel_highlight_index(&wheel, 0u) == ZCSR_WHEEL_ERR_CLOSED);
    assert(zcsr_wheel_highlight_angle(&wheel, 0.0f) == ZCSR_WHEEL_ERR_CLOSED);

    zcsr_wheel_init(&wheel);
    assert(zcsr_wheel_open(&wheel, 4u) == ZCSR_WHEEL_OK);
    assert(zcsr_wheel_set_entry(&wheel, 4u, 1u) == ZCSR_WHEEL_ERR_INDEX_OOR);
}

static void test_null_safety(void)
{
    zcsr_wheel_commit_result result;

    zcsr_wheel_init(0);
    assert(zcsr_wheel_open(0, 4u) == ZCSR_WHEEL_ERR_INVALID_ARG);
    assert(zcsr_wheel_set_entry(0, 0u, 1u) == ZCSR_WHEEL_ERR_INVALID_ARG);
    assert(zcsr_wheel_highlight_index(0, 0u) == ZCSR_WHEEL_ERR_INVALID_ARG);
    assert(zcsr_wheel_highlight_angle(0, 0.0f) == ZCSR_WHEEL_ERR_INVALID_ARG);
    result = zcsr_wheel_commit(0);
    assert(result.status == ZCSR_WHEEL_ERR_INVALID_ARG);
    assert(zcsr_wheel_cancel(0) == ZCSR_WHEEL_ERR_INVALID_ARG);
    assert(zcsr_wheel_close(0) == ZCSR_WHEEL_ERR_INVALID_ARG);
    assert(zcsr_wheel_state_of(0) == ZCSR_WHEEL_CLOSED);
    assert(zcsr_wheel_highlight_of(0) == 0u);
}

int main(void)
{
    test_open_and_commit();
    test_highlight_index_wrap();
    test_highlight_angle();
    test_cancel_no_event();
    test_reopen_reuse();
    test_open_bounds();
    test_closed_wheel_rejected();
    test_null_safety();
    return 0;
}
