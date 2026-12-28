#include "zcsr_input_map.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_bind_resolve_basic(void)
{
    zcsr_input_map map;
    zcsr_input_map_resolve_result result;

    zcsr_input_map_init(&map);
    assert(zcsr_input_map_bind(&map, 10u, 0u, 101u) == ZCSR_INPUT_MAP_OK);

    result = zcsr_input_map_resolve(&map, 10u, 0u);
    assert(result.status == ZCSR_INPUT_MAP_OK);
    assert(result.command_id == 101u);
    assert(result.scope_index == 0u);

    /* Same key, different modifiers: the base scope owns the key but the
     * modifiers do not match, so the lookup is shadowed.
     * 同键不同修饰键：基础作用域拥有该键但修饰键不匹配，解析被遮蔽。 */
    result = zcsr_input_map_resolve(&map, 10u, ZCSR_INPUT_MAP_MOD_SHIFT);
    assert(result.status == ZCSR_INPUT_MAP_ERR_SHADOWED);
    assert(result.command_id == 0u);
    assert(result.scope_index == 0u);

    result = zcsr_input_map_resolve(&map, 11u, 0u);
    assert(result.status == ZCSR_INPUT_MAP_ERR_UNBOUND);
    assert(result.command_id == 0u);
}

static void test_scope_stack_priority(void)
{
    zcsr_input_map map;
    zcsr_input_map_resolve_result result;
    uint32_t scope1;
    uint32_t scope2;

    zcsr_input_map_init(&map);
    assert(zcsr_input_map_bind(&map, 20u, 0u, 1u) == ZCSR_INPUT_MAP_OK);

    assert(zcsr_input_map_push_scope(&map, &scope1) == ZCSR_INPUT_MAP_OK);
    assert(scope1 == 1u);
    assert(zcsr_input_map_bind(&map, 20u, 0u, 2u) == ZCSR_INPUT_MAP_OK);

    assert(zcsr_input_map_push_scope(&map, &scope2) == ZCSR_INPUT_MAP_OK);
    assert(scope2 == 2u);
    assert(zcsr_input_map_bind(&map, 20u, ZCSR_INPUT_MAP_MOD_CTRL, 3u) == ZCSR_INPUT_MAP_OK);

    /* Top scope owns the key with Ctrl only; a plain press is shadowed by it.
     * 顶层作用域仅以 Ctrl 拥有该键；无修饰键按下被其遮蔽。 */
    result = zcsr_input_map_resolve(&map, 20u, 0u);
    assert(result.status == ZCSR_INPUT_MAP_ERR_SHADOWED);
    assert(result.scope_index == 2u);

    result = zcsr_input_map_resolve(&map, 20u, ZCSR_INPUT_MAP_MOD_CTRL);
    assert(result.status == ZCSR_INPUT_MAP_OK);
    assert(result.command_id == 3u);
    assert(result.scope_index == 2u);

    assert(zcsr_input_map_pop_scope(&map) == ZCSR_INPUT_MAP_OK);
    result = zcsr_input_map_resolve(&map, 20u, 0u);
    assert(result.status == ZCSR_INPUT_MAP_OK);
    assert(result.command_id == 2u);
    assert(result.scope_index == 1u);

    assert(zcsr_input_map_pop_scope(&map) == ZCSR_INPUT_MAP_OK);
    result = zcsr_input_map_resolve(&map, 20u, 0u);
    assert(result.status == ZCSR_INPUT_MAP_OK);
    assert(result.command_id == 1u);
    assert(result.scope_index == 0u);

    /* The base scope cannot be popped. 基础作用域不能被弹出。 */
    assert(zcsr_input_map_pop_scope(&map) == ZCSR_INPUT_MAP_ERR_SCOPE_EMPTY);
}

static void test_conflict_and_overwrite(void)
{
    zcsr_input_map map;
    zcsr_input_map_resolve_result result;

    zcsr_input_map_init(&map);
    assert(zcsr_input_map_bind(&map, 30u, 0u, 5u) == ZCSR_INPUT_MAP_OK);
    assert(zcsr_input_map_bind(&map, 30u, 0u, 6u) == ZCSR_INPUT_MAP_ERR_CONFLICT);

    /* Strict bind left the original binding intact.
     * 严格绑定保持既有绑定不变。 */
    result = zcsr_input_map_resolve(&map, 30u, 0u);
    assert(result.status == ZCSR_INPUT_MAP_OK);
    assert(result.command_id == 5u);

    assert(zcsr_input_map_bind_force(&map, 30u, 0u, 6u) == ZCSR_INPUT_MAP_OK);
    result = zcsr_input_map_resolve(&map, 30u, 0u);
    assert(result.command_id == 6u);

    /* A different modifier combination in the same scope is not a conflict.
     * 同一作用域内不同修饰键组合不算冲突。 */
    assert(zcsr_input_map_bind(&map, 30u, ZCSR_INPUT_MAP_MOD_SHIFT, 7u) == ZCSR_INPUT_MAP_OK);
    result = zcsr_input_map_resolve(&map, 30u, ZCSR_INPUT_MAP_MOD_SHIFT);
    assert(result.command_id == 7u);
}

static void test_unbind(void)
{
    zcsr_input_map map;

    zcsr_input_map_init(&map);
    assert(zcsr_input_map_bind(&map, 40u, 0u, 8u) == ZCSR_INPUT_MAP_OK);
    assert(zcsr_input_map_unbind(&map, 40u, 0u) == ZCSR_INPUT_MAP_OK);
    assert(zcsr_input_map_resolve(&map, 40u, 0u).status == ZCSR_INPUT_MAP_ERR_UNBOUND);
    assert(zcsr_input_map_unbind(&map, 40u, 0u) == ZCSR_INPUT_MAP_ERR_UNBOUND);
}

static void test_serialize_roundtrip(void)
{
    zcsr_input_map source;
    zcsr_input_map clone;
    char buffer[4096];
    uint32_t line = 0u;
    uint32_t scope1;
    zcsr_input_map_resolve_result a;
    zcsr_input_map_resolve_result b;

    zcsr_input_map_init(&source);
    assert(zcsr_input_map_bind(&source, 10u, 0u, 101u) == ZCSR_INPUT_MAP_OK);
    assert(zcsr_input_map_bind(&source, 11u, ZCSR_INPUT_MAP_MOD_CTRL, 102u) == ZCSR_INPUT_MAP_OK);
    assert(zcsr_input_map_push_scope(&source, &scope1) == ZCSR_INPUT_MAP_OK);
    assert(scope1 == 1u);
    assert(zcsr_input_map_bind(&source, 10u, 0u, 201u) == ZCSR_INPUT_MAP_OK);
    assert(zcsr_input_map_bind(&source, 12u, ZCSR_INPUT_MAP_MOD_ALT, 202u) == ZCSR_INPUT_MAP_OK);

    assert(zcsr_input_map_serialize(&source, buffer, sizeof(buffer)) > 0u);
    zcsr_input_map_init(&clone);
    assert(zcsr_input_map_deserialize(&clone, buffer, &line) == ZCSR_INPUT_MAP_OK);
    assert(zcsr_input_map_binding_count(&clone) == zcsr_input_map_binding_count(&source));

    a = zcsr_input_map_resolve(&source, 10u, 0u);
    b = zcsr_input_map_resolve(&clone, 10u, 0u);
    assert(a.status == b.status);
    assert(a.command_id == b.command_id);
    assert(a.scope_index == b.scope_index);

    a = zcsr_input_map_resolve(&source, 11u, ZCSR_INPUT_MAP_MOD_CTRL);
    b = zcsr_input_map_resolve(&clone, 11u, ZCSR_INPUT_MAP_MOD_CTRL);
    assert(a.status == b.status && a.command_id == b.command_id && a.scope_index == b.scope_index);

    a = zcsr_input_map_resolve(&source, 12u, ZCSR_INPUT_MAP_MOD_ALT);
    b = zcsr_input_map_resolve(&clone, 12u, ZCSR_INPUT_MAP_MOD_ALT);
    assert(a.status == b.status && a.command_id == b.command_id && a.scope_index == b.scope_index);

    /* Comments and blank lines are accepted. 注释行与空行被接受。 */
    zcsr_input_map_init(&clone);
    assert(zcsr_input_map_deserialize(&clone, "# comment\n\n  \nbind 0 10 0 101\n", &line) == ZCSR_INPUT_MAP_OK);
    assert(zcsr_input_map_binding_count(&clone) == 1u);
}

static void test_deserialize_invalid_lines(void)
{
    zcsr_input_map map;
    uint32_t line = 0u;

    zcsr_input_map_init(&map);
    /* Missing a field. 字段缺失。 */
    assert(zcsr_input_map_deserialize(&map, "bind 0 10 0\n", &line) == ZCSR_INPUT_MAP_ERR_SERIAL);
    assert(line == 1u);

    /* Unknown prefix. 未知前缀。 */
    assert(zcsr_input_map_deserialize(&map, "press 0 10 0 5\n", &line) == ZCSR_INPUT_MAP_ERR_SERIAL);

    /* Command ID 0 is invalid. Command ID 0 无效。 */
    assert(zcsr_input_map_deserialize(&map, "bind 0 10 0 0\n", &line) == ZCSR_INPUT_MAP_ERR_SERIAL);

    /* Trailing garbage after the numbers. 数字后的尾部垃圾字符。 */
    assert(zcsr_input_map_deserialize(&map, "bind 0 10 0 5 x\n", &line) == ZCSR_INPUT_MAP_ERR_SERIAL);

    /* Key code 0 is invalid. 键码 0 无效。 */
    assert(zcsr_input_map_deserialize(&map, "bind 0 0 0 5\n", &line) == ZCSR_INPUT_MAP_ERR_SERIAL);

    /* Line number points at the second bad line. 行号指向第二条非法行。 */
    assert(zcsr_input_map_deserialize(&map, "bind 0 10 0 5\nnonsense\n", &line) == ZCSR_INPUT_MAP_ERR_SERIAL);
    assert(line == 2u);

    /* A failed parse leaves an empty base map. 解析失败后保留空基础映射。 */
    assert(zcsr_input_map_binding_count(&map) == 0u);
}

static void test_capacity_bounds(void)
{
    zcsr_input_map map;
    uint32_t i;
    uint32_t pushed = 0u;

    zcsr_input_map_init(&map);

    /* Scope stack: base 1 + ZCSR_INPUT_MAP_SCOPE_CAP - 1 pushes.
     * 作用域栈：基础 1 个 + ZCSR_INPUT_MAP_SCOPE_CAP - 1 次压入。 */
    while (zcsr_input_map_push_scope(&map, 0) == ZCSR_INPUT_MAP_OK) {
        ++pushed;
    }
    assert(pushed == ZCSR_INPUT_MAP_SCOPE_CAP - 1u);
    assert(zcsr_input_map_push_scope(&map, 0) == ZCSR_INPUT_MAP_ERR_SCOPE_FULL);

    /* Binding table: fill every slot, then the next bind fails.
     * 绑定表：填满全部槽位后，下一次绑定失败。 */
    for (i = 0u; i < ZCSR_INPUT_MAP_BIND_CAP; ++i) {
        assert(zcsr_input_map_bind(&map, i + 1u, 0u, 1000u + i) == ZCSR_INPUT_MAP_OK);
    }
    assert(zcsr_input_map_binding_count(&map) == ZCSR_INPUT_MAP_BIND_CAP);
    assert(zcsr_input_map_bind(&map, ZCSR_INPUT_MAP_BIND_CAP + 1u, 0u, 9999u) == ZCSR_INPUT_MAP_ERR_TABLE_FULL);
}

static void test_null_safety(void)
{
    zcsr_input_map_resolve_result result;
    char buffer[64];

    /* Every entry point must tolerate a NULL state without crashing.
     * 所有入口在状态为 NULL 时必须安全返回，不得崩溃。 */
    zcsr_input_map_init(0);
    assert(zcsr_input_map_push_scope(0, 0) == ZCSR_INPUT_MAP_ERR_INVALID_ARG);
    assert(zcsr_input_map_pop_scope(0) == ZCSR_INPUT_MAP_ERR_INVALID_ARG);
    assert(zcsr_input_map_bind(0, 1u, 0u, 1u) == ZCSR_INPUT_MAP_ERR_INVALID_ARG);
    assert(zcsr_input_map_bind_force(0, 1u, 0u, 1u) == ZCSR_INPUT_MAP_ERR_INVALID_ARG);
    assert(zcsr_input_map_unbind(0, 1u, 0u) == ZCSR_INPUT_MAP_ERR_INVALID_ARG);
    result = zcsr_input_map_resolve(0, 1u, 0u);
    assert(result.status == ZCSR_INPUT_MAP_ERR_INVALID_ARG);
    assert(zcsr_input_map_binding_count(0) == 0u);
    assert(zcsr_input_map_serialize(0, buffer, sizeof(buffer)) == 0u);
    assert(zcsr_input_map_deserialize(0, "bind 0 1 0 1\n", 0) == ZCSR_INPUT_MAP_ERR_INVALID_ARG);
    assert(zcsr_input_map_deserialize((zcsr_input_map*)0, 0, 0) == ZCSR_INPUT_MAP_ERR_INVALID_ARG);
}

int main(void)
{
    test_bind_resolve_basic();
    test_scope_stack_priority();
    test_conflict_and_overwrite();
    test_unbind();
    test_serialize_roundtrip();
    test_deserialize_invalid_lines();
    test_capacity_bounds();
    test_null_safety();
    return 0;
}
