#ifndef ZCSR_WHEEL_SELECT_H
#define ZCSR_WHEEL_SELECT_H

/* zcsr_tools / common / zcsr_wheel_select
 * Pure state machine for a radial menu / emote wheel: sector highlight,
 * commit, cancel. Fixed storage, caller-owned state, no heap allocation, no
 * window / render / platform dependency. This layer owns selection state
 * only: sector geometry, icon placement, page composition and drawing live on
 * the UIM side; the wheel never sees a GL context, screen coordinates or a
 * window handle.
 * 圆盘菜单/表情轮的纯状态机：扇区高亮、提交、取消。固定存储，状态由调用方持有，
 * 不做堆分配，不依赖窗口/渲染/平台。本层只拥有选择状态：扇区几何、图标摆放、
 * 页面组合与绘制归 UIM；状态机不接触 GL 上下文、屏幕坐标或窗口句柄。 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum number of sectors in one wheel. Fixed embedded storage only.
 * 单个圆盘的最大扇区数。仅使用内嵌固定存储。 */
#define ZCSR_WHEEL_SECTOR_CAP 16u

typedef enum {
    ZCSR_WHEEL_CLOSED = 0,
    ZCSR_WHEEL_OPEN
} zcsr_wheel_state;

typedef enum {
    ZCSR_WHEEL_OK = 0,
    ZCSR_WHEEL_ERR_CLOSED,        /* wheel is not open / 圆盘未打开 */
    ZCSR_WHEEL_ERR_EMPTY,         /* open with zero sectors / 以零扇区打开 */
    ZCSR_WHEEL_ERR_INDEX_OOR,     /* sector index out of range / 扇区下标越界 */
    ZCSR_WHEEL_ERR_INVALID_ARG,   /* null argument / 空指针参数 */
    ZCSR_WHEEL_ERR_ALREADY_OPEN   /* open while already open / 重复打开 */
} zcsr_wheel_result;

/* Emitted selection event. The wheel reports a SELECT event only through a
 * successful commit; cancel/close report no event.
 * 发出的选择事件。圆盘只在成功提交时上报 SELECT 事件；取消/关闭不上报事件。 */
typedef enum {
    ZCSR_WHEEL_EVENT_NONE = 0,
    ZCSR_WHEEL_EVENT_SELECT
} zcsr_wheel_event;

typedef struct {
    uint32_t command_id;
    uint8_t occupied;
} zcsr_wheel_sector;

/* Pure state: the caller owns this struct and initializes it through
 * zcsr_wheel_init. Two distinct wheels never share state.
 * 纯状态：调用方持有本结构，并通过 zcsr_wheel_init 初始化。
 * 两个独立圆盘之间不共享任何状态。 */
typedef struct {
    zcsr_wheel_state state;
    uint32_t sector_count;
    uint32_t highlight;
    zcsr_wheel_sector sectors[ZCSR_WHEEL_SECTOR_CAP];
} zcsr_wheel_select;

/* Structured outcome of a commit. sector_index and command_id are valid only
 * when status == ZCSR_WHEEL_OK; event is ZCSR_WHEEL_EVENT_SELECT in that case.
 * 提交的结构化结果。仅当 status == ZCSR_WHEEL_OK 时 sector_index 与 command_id 有效；
 * 此时 event 为 ZCSR_WHEEL_EVENT_SELECT。 */
typedef struct {
    zcsr_wheel_result status;
    zcsr_wheel_event event;
    uint32_t sector_index;
    uint32_t command_id;
} zcsr_wheel_commit_result;

/* Initialize a closed wheel. No allocation; state is fully caller-owned.
 * 初始化为关闭状态。不分配内存，状态完全归调用方。 */
void zcsr_wheel_init(zcsr_wheel_select* wheel);

/* Open the wheel with sector_count sectors. The highlight starts at sector 0.
 * Rejects zero count, a count above the sector capacity, and a second open
 * while already open.
 * 以 sector_count 个扇区打开圆盘；高亮起始于扇区 0。
 * 零扇区、超过扇区容量以及已打开时重复打开均被拒绝。 */
zcsr_wheel_result zcsr_wheel_open(zcsr_wheel_select* wheel, uint32_t sector_count);

/* Attach a Command ID to a sector. Only valid while the wheel is open; the
 * index is checked against the current sector count.
 * 为扇区关联 Command ID。仅在圆盘打开时有效；下标按当前扇区数校验。 */
zcsr_wheel_result zcsr_wheel_set_entry(zcsr_wheel_select* wheel, uint32_t index, uint32_t command_id);

/* Move the highlight to a sector index. The index wraps around modulo the
 * sector count. Only valid while open.
 * 把高亮移到指定扇区下标；按下标对扇区数取模环绕。仅在圆盘打开时有效。 */
zcsr_wheel_result zcsr_wheel_highlight_index(zcsr_wheel_select* wheel, uint32_t index);

/* Move the highlight by direction angle (radians, measured around the wheel
 * center). Sectors are laid out evenly over 2*PI; the sector containing the
 * angle is highlighted. Only valid while open.
 * 按方向角（弧度，绕圆盘中心）移动高亮。扇区在 2*PI 内均匀分布，
 * 命中角度所在扇区被高亮。仅在圆盘打开时有效。 */
zcsr_wheel_result zcsr_wheel_highlight_angle(zcsr_wheel_select* wheel, float angle_rad);

/* Commit the highlighted sector. On success the wheel reports the selected
 * sector index and its Command ID, then closes (one-shot). A second commit on
 * the closed wheel is rejected as CLOSED.
 * 提交当前高亮扇区。成功时上报所选扇区下标与 Command ID，随后圆盘关闭（一次性）。
 * 对已关闭圆盘再次提交以 CLOSED 拒绝。 */
zcsr_wheel_commit_result zcsr_wheel_commit(zcsr_wheel_select* wheel);

/* Dismiss without reporting an event. Idempotent: cancelling a closed wheel
 * is OK and leaves it closed.
 * 放弃选择，不上报事件。幂等：关闭状态下取消返回 OK，保持关闭。 */
zcsr_wheel_result zcsr_wheel_cancel(zcsr_wheel_select* wheel);

/* Force close without reporting an event. Same storage cleanup as cancel.
 * 强制关闭，不上报事件。存储清理与取消相同。 */
zcsr_wheel_result zcsr_wheel_close(zcsr_wheel_select* wheel);

/* Current lifecycle state. 当前生命周期状态。 */
zcsr_wheel_state zcsr_wheel_state_of(const zcsr_wheel_select* wheel);

/* Current highlighted sector index (valid only while open).
 * 当前高亮扇区下标（仅在打开时有效）。 */
uint32_t zcsr_wheel_highlight_of(const zcsr_wheel_select* wheel);

#ifdef __cplusplus
}
#endif

#endif /* ZCSR_WHEEL_SELECT_H */
