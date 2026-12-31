/* zcsr_tools / open_world / zcsr_open_world_inventory — implementation. */
#include "zcsr_open_world_inventory.h"

#include <string.h>

void zcsr_open_world_inventory_init(zcsr_Inventory *inv, uint32_t slot_count) {
    if (!inv) return;
    memset(inv, 0, sizeof(*inv));
    if (slot_count > ZCSR_OW_INVENTORY_MAX_SLOTS) slot_count = ZCSR_OW_INVENTORY_MAX_SLOTS;
    inv->slot_count = slot_count;
}

zcsr_InventoryResult zcsr_open_world_inventory_add(zcsr_Inventory *inv, uint32_t item_id,
                                                   uint32_t count, uint32_t max_stack) {
    uint32_t i;
    uint32_t remaining = count;
    if (!inv || item_id == 0u || count == 0u || max_stack == 0u)
        return ZCSR_OW_INVENTORY_ERR_ARGUMENT;
    for (i = 0u; i < inv->slot_count && remaining > 0u; i++) {
        zcsr_InventorySlot *s = &inv->slots[i];
        if (s->item_id == item_id && s->count < s->max_stack) {
            uint32_t room = s->max_stack - s->count;
            uint32_t take = remaining < room ? remaining : room;
            s->count += take;
            remaining -= take;
        }
    }
    for (i = 0u; i < inv->slot_count && remaining > 0u; i++) {
        zcsr_InventorySlot *s = &inv->slots[i];
        if (s->item_id == 0u) {
            uint32_t take = remaining < max_stack ? remaining : max_stack;
            s->item_id = item_id;
            s->count = take;
            s->max_stack = max_stack;
            remaining -= take;
        }
    }
    return remaining == 0u ? ZCSR_OW_INVENTORY_OK : ZCSR_OW_INVENTORY_ERR_FULL;
}

zcsr_InventoryResult zcsr_open_world_inventory_remove(zcsr_Inventory *inv, uint32_t item_id,
                                                      uint32_t count) {
    uint32_t i;
    uint32_t remaining = count;
    if (!inv || item_id == 0u || count == 0u) return ZCSR_OW_INVENTORY_ERR_ARGUMENT;
    if (zcsr_open_world_inventory_count(inv, item_id) < count)
        return ZCSR_OW_INVENTORY_ERR_NOT_FOUND;
    for (i = inv->slot_count; i > 0u && remaining > 0u; i--) {
        zcsr_InventorySlot *s = &inv->slots[i - 1u];
        if (s->item_id == item_id) {
            uint32_t take = remaining < s->count ? remaining : s->count;
            s->count -= take;
            remaining -= take;
            if (s->count == 0u) {
                s->item_id = 0u;
                s->max_stack = 0u;
            }
        }
    }
    return remaining == 0u ? ZCSR_OW_INVENTORY_OK : ZCSR_OW_INVENTORY_ERR_NOT_FOUND;
}

uint32_t zcsr_open_world_inventory_count(const zcsr_Inventory *inv, uint32_t item_id) {
    uint32_t i, total = 0u;
    if (!inv || item_id == 0u) return 0u;
    for (i = 0u; i < inv->slot_count; i++) {
        if (inv->slots[i].item_id == item_id) total += inv->slots[i].count;
    }
    return total;
}

zcsr_InventoryResult zcsr_open_world_inventory_split(zcsr_Inventory *inv, uint32_t slot_index,
                                                     uint32_t count, uint32_t *out_new_index) {
    zcsr_InventorySlot *src;
    uint32_t i;
    if (!inv || !out_new_index || count == 0u) return ZCSR_OW_INVENTORY_ERR_ARGUMENT;
    if (slot_index >= inv->slot_count) return ZCSR_OW_INVENTORY_ERR_NOT_FOUND;
    src = &inv->slots[slot_index];
    if (src->item_id == 0u) return ZCSR_OW_INVENTORY_ERR_NOT_FOUND;
    if (count >= src->count) return ZCSR_OW_INVENTORY_ERR_RANGE;
    for (i = 0u; i < inv->slot_count; i++) {
        if (inv->slots[i].item_id == 0u) {
            inv->slots[i].item_id = src->item_id;
            inv->slots[i].count = count;
            inv->slots[i].max_stack = src->max_stack;
            src->count -= count;
            *out_new_index = i;
            return ZCSR_OW_INVENTORY_OK;
        }
    }
    return ZCSR_OW_INVENTORY_ERR_FULL;
}

zcsr_InventoryResult zcsr_open_world_inventory_merge(zcsr_Inventory *inv, uint32_t from_index,
                                                     uint32_t to_index) {
    zcsr_InventorySlot *a;
    zcsr_InventorySlot *b;
    uint32_t room;
    uint32_t take;
    if (!inv || from_index == to_index) return ZCSR_OW_INVENTORY_ERR_ARGUMENT;
    if (from_index >= inv->slot_count || to_index >= inv->slot_count)
        return ZCSR_OW_INVENTORY_ERR_NOT_FOUND;
    a = &inv->slots[from_index];
    b = &inv->slots[to_index];
    if (a->item_id == 0u || b->item_id == 0u) return ZCSR_OW_INVENTORY_ERR_NOT_FOUND;
    if (a->item_id != b->item_id) return ZCSR_OW_INVENTORY_ERR_TYPE;
    if (b->count >= b->max_stack) return ZCSR_OW_INVENTORY_ERR_FULL;
    room = b->max_stack - b->count;
    take = a->count < room ? a->count : room;
    b->count += take;
    a->count -= take;
    if (a->count == 0u) {
        a->item_id = 0u;
        a->max_stack = 0u;
    }
    return ZCSR_OW_INVENTORY_OK;
}
