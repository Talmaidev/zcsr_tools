#ifndef ZCSR_OPEN_WORLD_INVENTORY_H
#define ZCSR_OPEN_WORLD_INVENTORY_H
/* zcsr_tools / open_world / zcsr_open_world_inventory — slots / stacks /
 * add / remove / split / merge. Fixed storage, no heap. */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZCSR_OW_INVENTORY_MAX_SLOTS 64u

typedef enum zcsr_InventoryResult {
    ZCSR_OW_INVENTORY_OK = 0,
    ZCSR_OW_INVENTORY_ERR_ARGUMENT,
    ZCSR_OW_INVENTORY_ERR_FULL,
    ZCSR_OW_INVENTORY_ERR_NOT_FOUND,
    ZCSR_OW_INVENTORY_ERR_RANGE,
    ZCSR_OW_INVENTORY_ERR_TYPE
} zcsr_InventoryResult;

typedef struct zcsr_InventorySlot {
    uint32_t item_id; /* 0 = empty */
    uint32_t count;
    uint32_t max_stack;
} zcsr_InventorySlot;

typedef struct zcsr_Inventory {
    zcsr_InventorySlot slots[ZCSR_OW_INVENTORY_MAX_SLOTS];
    uint32_t slot_count;
} zcsr_Inventory;

void zcsr_open_world_inventory_init(zcsr_Inventory *inv, uint32_t slot_count);
zcsr_InventoryResult zcsr_open_world_inventory_add(zcsr_Inventory *inv, uint32_t item_id,
                                                   uint32_t count, uint32_t max_stack);
zcsr_InventoryResult zcsr_open_world_inventory_remove(zcsr_Inventory *inv, uint32_t item_id,
                                                      uint32_t count);
uint32_t zcsr_open_world_inventory_count(const zcsr_Inventory *inv, uint32_t item_id);
/* Split count from slot_index into a new slot (appended or first empty);
 * the new slot receives the same item_id and max_stack. */
zcsr_InventoryResult zcsr_open_world_inventory_split(zcsr_Inventory *inv, uint32_t slot_index,
                                                     uint32_t count, uint32_t *out_new_index);
/* Merge slot from_index into to_index (same item_id, destination capacity). */
zcsr_InventoryResult zcsr_open_world_inventory_merge(zcsr_Inventory *inv, uint32_t from_index,
                                                     uint32_t to_index);

#ifdef __cplusplus
}
#endif
#endif /* ZCSR_OPEN_WORLD_INVENTORY_H */
