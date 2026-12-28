#include "zcsr_input_map.h"

#include <stdio.h>
#include <string.h>

static const zcsr_input_map_entry* find_exact_const(
    const zcsr_input_map* map,
    uint32_t scope,
    uint32_t key_code,
    uint32_t modifiers)
{
    uint32_t i;

    for (i = 0u; i < ZCSR_INPUT_MAP_BIND_CAP; ++i) {
        const zcsr_input_map_entry* entry = &map->entries[i];
        if (entry->occupied &&
            entry->scope_index == scope &&
            entry->key_code == key_code &&
            entry->modifiers == modifiers) {
            return entry;
        }
    }
    return 0;
}

static zcsr_input_map_entry* find_exact(
    zcsr_input_map* map,
    uint32_t scope,
    uint32_t key_code,
    uint32_t modifiers)
{
    return (zcsr_input_map_entry*)find_exact_const(map, scope, key_code, modifiers);
}

static const zcsr_input_map_entry* find_key_in_scope(
    const zcsr_input_map* map,
    uint32_t scope,
    uint32_t key_code)
{
    uint32_t i;

    for (i = 0u; i < ZCSR_INPUT_MAP_BIND_CAP; ++i) {
        const zcsr_input_map_entry* entry = &map->entries[i];
        if (entry->occupied &&
            entry->scope_index == scope &&
            entry->key_code == key_code) {
            return entry;
        }
    }
    return 0;
}

static int entries_less(const zcsr_input_map* map, uint32_t a, uint32_t b)
{
    const zcsr_input_map_entry* x = &map->entries[a];
    const zcsr_input_map_entry* y = &map->entries[b];

    if (x->scope_index != y->scope_index) {
        return x->scope_index < y->scope_index;
    }
    if (x->key_code != y->key_code) {
        return x->key_code < y->key_code;
    }
    return x->modifiers < y->modifiers;
}

void zcsr_input_map_init(zcsr_input_map* map)
{
    if (map == 0) {
        return;
    }
    memset(map, 0, sizeof(*map));
    map->scope_count = 1u; /* base scope 基础作用域 */
}

zcsr_input_map_result zcsr_input_map_push_scope(zcsr_input_map* map, uint32_t* out_scope_index)
{
    if (map == 0) {
        return ZCSR_INPUT_MAP_ERR_INVALID_ARG;
    }
    if (map->scope_count >= ZCSR_INPUT_MAP_SCOPE_CAP) {
        return ZCSR_INPUT_MAP_ERR_SCOPE_FULL;
    }
    if (out_scope_index != 0) {
        *out_scope_index = map->scope_count;
    }
    ++map->scope_count;
    return ZCSR_INPUT_MAP_OK;
}

zcsr_input_map_result zcsr_input_map_pop_scope(zcsr_input_map* map)
{
    uint32_t drop_scope;
    uint32_t i;

    if (map == 0) {
        return ZCSR_INPUT_MAP_ERR_INVALID_ARG;
    }
    if (map->scope_count <= 1u) {
        return ZCSR_INPUT_MAP_ERR_SCOPE_EMPTY;
    }
    drop_scope = map->scope_count - 1u;
    for (i = 0u; i < ZCSR_INPUT_MAP_BIND_CAP; ++i) {
        zcsr_input_map_entry* entry = &map->entries[i];
        if (entry->occupied && entry->scope_index == drop_scope) {
            entry->occupied = 0u;
        }
    }
    --map->scope_count;
    return ZCSR_INPUT_MAP_OK;
}

static zcsr_input_map_result bind_common(
    zcsr_input_map* map,
    uint32_t key_code,
    uint32_t modifiers,
    uint32_t command_id,
    int overwrite)
{
    uint32_t scope;
    zcsr_input_map_entry* existing;
    uint32_t slot;

    if (map == 0 || key_code == 0u || command_id == ZCSR_INPUT_MAP_COMMAND_NONE) {
        return ZCSR_INPUT_MAP_ERR_INVALID_ARG;
    }
    scope = map->scope_count - 1u;
    existing = find_exact(map, scope, key_code, modifiers);
    if (existing != 0) {
        if (!overwrite) {
            return ZCSR_INPUT_MAP_ERR_CONFLICT;
        }
        existing->command_id = command_id;
        return ZCSR_INPUT_MAP_OK;
    }
    for (slot = 0u; slot < ZCSR_INPUT_MAP_BIND_CAP; ++slot) {
        if (!map->entries[slot].occupied) {
            break;
        }
    }
    if (slot == ZCSR_INPUT_MAP_BIND_CAP) {
        return ZCSR_INPUT_MAP_ERR_TABLE_FULL;
    }
    map->entries[slot].key_code = key_code;
    map->entries[slot].modifiers = modifiers;
    map->entries[slot].command_id = command_id;
    map->entries[slot].scope_index = scope;
    map->entries[slot].occupied = 1u;
    return ZCSR_INPUT_MAP_OK;
}

zcsr_input_map_result zcsr_input_map_bind(
    zcsr_input_map* map,
    uint32_t key_code,
    uint32_t modifiers,
    uint32_t command_id)
{
    return bind_common(map, key_code, modifiers, command_id, 0);
}

zcsr_input_map_result zcsr_input_map_bind_force(
    zcsr_input_map* map,
    uint32_t key_code,
    uint32_t modifiers,
    uint32_t command_id)
{
    return bind_common(map, key_code, modifiers, command_id, 1);
}

zcsr_input_map_result zcsr_input_map_unbind(
    zcsr_input_map* map,
    uint32_t key_code,
    uint32_t modifiers)
{
    uint32_t scope;
    zcsr_input_map_entry* existing;

    if (map == 0 || key_code == 0u) {
        return ZCSR_INPUT_MAP_ERR_INVALID_ARG;
    }
    for (scope = map->scope_count; scope-- > 0u; ) {
        existing = find_exact(map, scope, key_code, modifiers);
        if (existing != 0) {
            existing->occupied = 0u;
            return ZCSR_INPUT_MAP_OK;
        }
    }
    return ZCSR_INPUT_MAP_ERR_UNBOUND;
}

zcsr_input_map_resolve_result zcsr_input_map_resolve(
    const zcsr_input_map* map,
    uint32_t key_code,
    uint32_t modifiers)
{
    zcsr_input_map_resolve_result result;
    uint32_t scope;

    memset(&result, 0, sizeof(result));
    if (map == 0) {
        result.status = ZCSR_INPUT_MAP_ERR_INVALID_ARG;
        return result;
    }
    if (key_code == 0u) {
        result.status = ZCSR_INPUT_MAP_ERR_UNBOUND;
        return result;
    }
    for (scope = map->scope_count; scope-- > 0u; ) {
        const zcsr_input_map_entry* exact = find_exact_const(map, scope, key_code, modifiers);
        if (exact != 0) {
            result.status = ZCSR_INPUT_MAP_OK;
            result.command_id = exact->command_id;
            result.scope_index = scope;
            result.bound_modifiers = exact->modifiers;
            return result;
        }
        const zcsr_input_map_entry* owner = find_key_in_scope(map, scope, key_code);
        if (owner != 0) {
            result.status = ZCSR_INPUT_MAP_ERR_SHADOWED;
            result.scope_index = scope;
            result.bound_modifiers = owner->modifiers;
            return result;
        }
    }
    result.status = ZCSR_INPUT_MAP_ERR_UNBOUND;
    return result;
}

uint32_t zcsr_input_map_binding_count(const zcsr_input_map* map)
{
    uint32_t count = 0u;
    uint32_t i;

    if (map == 0) {
        return 0u;
    }
    for (i = 0u; i < ZCSR_INPUT_MAP_BIND_CAP; ++i) {
        if (map->entries[i].occupied) {
            ++count;
        }
    }
    return count;
}

uint32_t zcsr_input_map_serialize(const zcsr_input_map* map, char* out, uint32_t cap)
{
    uint32_t order[ZCSR_INPUT_MAP_BIND_CAP];
    uint32_t n = 0u;
    uint32_t i;
    uint32_t j;
    size_t written = 0u;

    if (map == 0 || out == 0 || cap == 0u) {
        return 0u;
    }
    out[0] = '\0';

    for (i = 0u; i < ZCSR_INPUT_MAP_BIND_CAP; ++i) {
        if (map->entries[i].occupied) {
            order[n++] = i;
        }
    }
    /* Deterministic insertion sort: scope, key_code, modifiers.
     * 确定性插入排序：scope、key_code、modifiers。 */
    for (i = 1u; i < n; ++i) {
        uint32_t key = order[i];
        j = i;
        while (j > 0u && entries_less(map, key, order[j - 1u])) {
            order[j] = order[j - 1u];
            --j;
        }
        order[j] = key;
    }

    for (i = 0u; i < n; ++i) {
        const zcsr_input_map_entry* entry = &map->entries[order[i]];
        char line[96];
        int len = snprintf(line, sizeof(line), "bind %u %u %u %u\n",
            entry->scope_index, entry->key_code, entry->modifiers, entry->command_id);
        if (len < 0) {
            len = 0;
        }
        if ((size_t)len >= sizeof(line)) {
            len = (int)sizeof(line) - 1;
        }
        if (written + (size_t)len + 1u >= cap) {
            size_t space = cap > 1u ? cap - 1u : 0u;
            size_t room = space > written ? space - written : 0u;
            if (room > 0u) {
                memcpy(out + written, line, room);
                written += room;
            }
            break;
        }
        memcpy(out + written, line, (size_t)len);
        written += (size_t)len;
    }
    out[written] = '\0';
    return (uint32_t)written;
}

static int serial_number_follows(const char* q)
{
    while (*q == ' ' || *q == '\t') {
        ++q;
    }
    if (*q < '0' || *q > '9') {
        return 0;
    }
    while (*q >= '0' && *q <= '9') {
        ++q;
    }
    return 1;
}

zcsr_input_map_result zcsr_input_map_deserialize(
    zcsr_input_map* map,
    const char* text,
    uint32_t* out_line)
{
    uint32_t line_no = 0u;
    const char* cursor = text;
    zcsr_input_map_result result = ZCSR_INPUT_MAP_OK;

    if (map == 0 || text == 0) {
        return ZCSR_INPUT_MAP_ERR_INVALID_ARG;
    }
    zcsr_input_map_init(map);

    while (cursor != 0 && *cursor != '\0') {
        const char* nl = strchr(cursor, '\n');
        size_t line_len = nl != 0 ? (size_t)(nl - cursor) : strlen(cursor);
        char line[128];
        const char* p;
        uint32_t scope;
        uint32_t key_code;
        uint32_t modifiers;
        uint32_t command_id;
        int matched;
        const char* q;
        uint32_t k;

        ++line_no;
        if (line_len >= sizeof(line)) {
            result = ZCSR_INPUT_MAP_ERR_SERIAL;
            break;
        }
        memcpy(line, cursor, line_len);
        line[line_len] = '\0';
        if (line_len > 0u && line[line_len - 1u] == '\r') {
            line[line_len - 1u] = '\0';
        }

        p = line;
        while (*p == ' ' || *p == '\t') {
            ++p;
        }
        if (*p == '\0' || *p == '#') {
            cursor = nl != 0 ? nl + 1 : 0;
            continue;
        }
        if (p[0] != 'b' || p[1] != 'i' || p[2] != 'n' || p[3] != 'd' ||
            (p[4] != ' ' && p[4] != '\t')) {
            result = ZCSR_INPUT_MAP_ERR_SERIAL;
            break;
        }

        matched = sscanf(p + 5, "%u %u %u %u", &scope, &key_code, &modifiers, &command_id);
        if (matched != 4) {
            result = ZCSR_INPUT_MAP_ERR_SERIAL;
            break;
        }
        /* Strict remainder check: four plain decimal numbers and nothing else.
         * 严格剩余校验：恰好四个十进制数字，其后不得有其他字符。 */
        q = p + 5;
        for (k = 0u; k < 4u; ++k) {
            if (!serial_number_follows(q)) {
                result = ZCSR_INPUT_MAP_ERR_SERIAL;
                break;
            }
            while (*q == ' ' || *q == '\t') {
                ++q;
            }
            while (*q >= '0' && *q <= '9') {
                ++q;
            }
        }
        if (result != ZCSR_INPUT_MAP_OK) {
            break;
        }
        while (*q == ' ' || *q == '\t') {
            ++q;
        }
        if (*q != '\0') {
            result = ZCSR_INPUT_MAP_ERR_SERIAL;
            break;
        }
        if (key_code == 0u || command_id == ZCSR_INPUT_MAP_COMMAND_NONE) {
            result = ZCSR_INPUT_MAP_ERR_SERIAL;
            break;
        }
        while (scope >= map->scope_count) {
            if (map->scope_count >= ZCSR_INPUT_MAP_SCOPE_CAP) {
                result = ZCSR_INPUT_MAP_ERR_SERIAL;
                break;
            }
            ++map->scope_count;
        }
        if (result != ZCSR_INPUT_MAP_OK) {
            break;
        }
        if (find_exact(map, scope, key_code, modifiers) != 0) {
            result = ZCSR_INPUT_MAP_ERR_SERIAL;
            break;
        }
        {
            uint32_t slot;
            for (slot = 0u; slot < ZCSR_INPUT_MAP_BIND_CAP; ++slot) {
                if (!map->entries[slot].occupied) {
                    break;
                }
            }
            if (slot == ZCSR_INPUT_MAP_BIND_CAP) {
                result = ZCSR_INPUT_MAP_ERR_TABLE_FULL;
                break;
            }
            map->entries[slot].key_code = key_code;
            map->entries[slot].modifiers = modifiers;
            map->entries[slot].command_id = command_id;
            map->entries[slot].scope_index = scope;
            map->entries[slot].occupied = 1u;
        }
        cursor = nl != 0 ? nl + 1 : 0;
    }

    if (out_line != 0) {
        *out_line = line_no;
    }
    if (result != ZCSR_INPUT_MAP_OK) {
        /* Never leave a half-applied table: reset to the empty base map.
         * 绝不保留半应用的表：重置为空基础映射。 */
        zcsr_input_map_init(map);
    }
    return result;
}
