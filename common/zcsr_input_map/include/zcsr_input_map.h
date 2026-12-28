#ifndef ZCSR_INPUT_MAP_H
#define ZCSR_INPUT_MAP_H

/* zcsr_tools / common / zcsr_input_map
 * Platform-neutral key-to-Command-ID binding table with a scope stack and
 * structured diagnostics. This module holds pure state only: it depends on
 * no window, render, platform or editor header, performs no heap allocation,
 * and the caller owns the state (it may live on the stack). The runtime host
 * owns persistence and lookup; the editor does not hold this map.
 * 平台中立的按键→Command ID 绑定表，带作用域栈与结构化诊断。
 * 本模块只持有纯状态：不依赖窗口、渲染、平台或编辑器头文件，不做堆分配，
 * 状态由调用方持有（可栈上使用）。持久化与查表归 runtime 宿主；editor 不持有本映射。 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Fixed capacities. All storage is embedded in the map; there is no dynamic
 * allocation.
 * 固定容量。所有存储内嵌在映射结构中，不做动态分配。 */
#define ZCSR_INPUT_MAP_BIND_CAP 64u
#define ZCSR_INPUT_MAP_SCOPE_CAP 8u

/* Modifier bitmask (platform-neutral). The bit values are opaque to the
 * platform adapter; the adapter translates real modifier keys into this mask.
 * 修饰键位掩码（平台中立）。位值对平台适配器不透明，适配器把真实修饰键翻译成本掩码。 */
#define ZCSR_INPUT_MAP_MOD_SHIFT 0x1u
#define ZCSR_INPUT_MAP_MOD_CTRL  0x2u
#define ZCSR_INPUT_MAP_MOD_ALT   0x4u
#define ZCSR_INPUT_MAP_MOD_META  0x8u

/* Command ID 0 is invalid / none; every real Command ID must be non-zero.
 * Command ID 0 表示无效/无；所有真实 Command ID 必须非零。 */
#define ZCSR_INPUT_MAP_COMMAND_NONE 0u

typedef enum {
    ZCSR_INPUT_MAP_OK = 0,
    ZCSR_INPUT_MAP_ERR_UNBOUND,      /* no scope owns this key / 未绑定该键 */
    ZCSR_INPUT_MAP_ERR_SHADOWED,     /* blocked by a higher-priority scope / 被更高优先级作用域遮蔽 */
    ZCSR_INPUT_MAP_ERR_CONFLICT,     /* exact duplicate inside the same scope / 同作用域重复绑定冲突 */
    ZCSR_INPUT_MAP_ERR_TABLE_FULL,   /* binding capacity exhausted / 绑定表容量已满 */
    ZCSR_INPUT_MAP_ERR_SCOPE_FULL,   /* scope stack capacity exhausted / 作用域栈容量已满 */
    ZCSR_INPUT_MAP_ERR_SCOPE_EMPTY,  /* cannot pop the base scope / 不能弹出基础作用域 */
    ZCSR_INPUT_MAP_ERR_INVALID_ARG,  /* null or out-of-range argument / 空指针或越界参数 */
    ZCSR_INPUT_MAP_ERR_SERIAL        /* deserialize: malformed line / 反序列化：非法行 */
} zcsr_input_map_result;

/* Per-binding record. Exposed only so the fixed storage can be embedded in
 * the public state struct; callers must not mutate fields directly.
 * 单条绑定记录。仅为让固定存储内嵌在公开状态结构中而暴露；调用方不得直接改字段。 */
typedef struct {
    uint32_t key_code;
    uint32_t modifiers;
    uint32_t command_id;
    uint32_t scope_index;
    uint8_t occupied;
} zcsr_input_map_entry;

/* Pure state: the caller owns this struct and zero-initializes it through
 * zcsr_input_map_init. Two distinct maps never share state.
 * 纯状态：调用方持有本结构，并通过 zcsr_input_map_init 清零初始化。
 * 两个独立映射之间不共享任何状态。 */
typedef struct {
    uint32_t scope_count;
    zcsr_input_map_entry entries[ZCSR_INPUT_MAP_BIND_CAP];
} zcsr_input_map;

/* Structured outcome of a resolve call. command_id is valid only when
 * status == ZCSR_INPUT_MAP_OK; scope_index identifies the scope that produced
 * the match or the scope that blocks the lookup; bound_modifiers carries the
 * modifiers bound in that blocking scope for the SHADOWED diagnostic.
 * resolve 的结构化结果。仅当 status == ZCSR_INPUT_MAP_OK 时 command_id 有效；
 * scope_index 给出命中作用域或遮蔽作用域；bound_modifiers 携带遮蔽作用域中的已绑定修饰键。 */
typedef struct {
    zcsr_input_map_result status;
    uint32_t command_id;
    uint32_t scope_index;
    uint32_t bound_modifiers;
} zcsr_input_map_resolve_result;

/* Initialize a map. A base scope (index 0) is created so the map is usable
 * without an explicit push. No allocation; state is fully caller-owned.
 * 初始化映射。创建基础作用域（下标 0），无需显式 push 即可使用。
 * 不分配内存，状态完全归调用方。 */
void zcsr_input_map_init(zcsr_input_map* map);

/* Push a new scope on top of the stack. The new scope has higher priority
 * than every existing scope. out_scope_index may be NULL.
 * 在栈顶压入新作用域；新作用域优先级高于所有既有作用域。
 * out_scope_index 可为 NULL。 */
zcsr_input_map_result zcsr_input_map_push_scope(zcsr_input_map* map, uint32_t* out_scope_index);

/* Pop the top scope and remove every binding owned by it. The base scope
 * (index 0) cannot be popped.
 * 弹出栈顶作用域，并移除其拥有的全部绑定。基础作用域（下标 0）不能被弹出。 */
zcsr_input_map_result zcsr_input_map_pop_scope(zcsr_input_map* map);

/* Strict bind: attach key_code + modifiers to command_id in the topmost
 * scope. An exact duplicate (same key_code + modifiers) inside that scope is
 * rejected with ZCSR_INPUT_MAP_ERR_CONFLICT; the existing binding is left
 * untouched.
 * 严格绑定：在栈顶作用域把 key_code + modifiers 关联到 command_id。
 * 同一作用域内的完全重复绑定以 CONFLICT 拒绝，既有绑定保持不变。 */
zcsr_input_map_result zcsr_input_map_bind(zcsr_input_map* map, uint32_t key_code, uint32_t modifiers, uint32_t command_id);

/* Explicit overwrite: attach key_code + modifiers to command_id in the
 * topmost scope, replacing an existing exact binding if present; otherwise a
 * new entry is inserted.
 * 显式覆盖：在栈顶作用域把 key_code + modifiers 关联到 command_id；
 * 若存在完全相同的既有绑定则替换，否则插入新条目。 */
zcsr_input_map_result zcsr_input_map_bind_force(zcsr_input_map* map, uint32_t key_code, uint32_t modifiers, uint32_t command_id);

/* Remove the exact key_code + modifiers binding from the topmost scope that
 * owns it. ZCSR_INPUT_MAP_ERR_UNBOUND is returned when no scope has the exact
 * binding.
 * 从拥有该完全匹配绑定的最上层作用域中移除它。
 * 若没有任何作用域持有该绑定，返回 UNBOUND。 */
zcsr_input_map_result zcsr_input_map_unbind(zcsr_input_map* map, uint32_t key_code, uint32_t modifiers);

/* Resolve an input event. The search starts at the top scope and descends.
 * The first scope that owns the key decides: an exact modifier match returns
 * its command; a modifier mismatch rejects SHADOWED (lower scopes are
 * blocked). A key owned by no scope rejects UNBOUND.
 * 解析输入事件。搜索自栈顶向下。第一个拥有该键的作用域作裁决：
 * 修饰键完全匹配则返回其命令；修饰键不匹配则以 SHADOWED 拒绝（下层作用域被阻断）。
 * 没有任何作用域拥有该键时返回 UNBOUND。 */
zcsr_input_map_resolve_result zcsr_input_map_resolve(const zcsr_input_map* map, uint32_t key_code, uint32_t modifiers);

/* Number of occupied bindings (for tests and introspection).
 * 已占用绑定条数（供测试与内省使用）。 */
uint32_t zcsr_input_map_binding_count(const zcsr_input_map* map);

/* Serialize the binding table to stable text lines into caller memory.
 * Line format (decimal, whitespace separated):
 *   bind <scope_index> <key_code> <modifiers> <command_id>
 * Entries are emitted deterministically sorted by (scope, key_code,
 * modifiers). Returns the number of chars written excluding the NUL
 * terminator; the output is always NUL-terminated; when truncated the count
 * is clamped to cap - 1. cap == 0 returns 0.
 * 把绑定表序列化为稳定文本行，写入调用方内存。行格式（十进制，空白分隔）：
 *   bind <scope_index> <key_code> <modifiers> <command_id>
 * 条目按 (scope, key_code, modifiers) 确定性排序输出。返回不含 NUL 结束符的字符数；
 * 输出始终以 NUL 结束；截断时计数钳制到 cap - 1。cap 为 0 时返回 0。 */
uint32_t zcsr_input_map_serialize(const zcsr_input_map* map, char* out, uint32_t cap);

/* Strictly parse serialized text and replace the map's state. Blank lines and
 * lines starting with '#' are ignored; any other malformed line rejects with
 * ZCSR_INPUT_MAP_ERR_SERIAL and reports the 1-based line number through
 * out_line (may be NULL). Deserialize restores the base scope before parsing.
 * 严格解析序列化文本并替换映射状态。空行与以 '#' 开头的行被忽略；
 * 其余任何非法行以 SERIAL 拒绝，并经 out_line 上报 1 基行号（可为 NULL）。
 * 反序列化在解析前恢复基础作用域。 */
zcsr_input_map_result zcsr_input_map_deserialize(zcsr_input_map* map, const char* text, uint32_t* out_line);

#ifdef __cplusplus
}
#endif

#endif /* ZCSR_INPUT_MAP_H */
