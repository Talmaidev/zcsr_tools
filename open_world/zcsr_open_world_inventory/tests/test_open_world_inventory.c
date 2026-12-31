/* test_open_world_inventory.c — inventory pack contract. */
#include "zcsr_open_world_inventory.h"

#include <stdio.h>

static int fails = 0;
#define CK(label, cond) do { if (!(cond)) { printf("FAIL: %s\n", label); fails++; } } while (0)

int main(void) {
    zcsr_Inventory inv;
    uint32_t new_index = 99u;
    zcsr_open_world_inventory_init(&inv, 4u);
    CK("add stack split across slots",
       zcsr_open_world_inventory_add(&inv, 5u, 7u, 5u) == ZCSR_OW_INVENTORY_OK);
    CK("total 7", zcsr_open_world_inventory_count(&inv, 5u) == 7u);
    CK("two slots used", inv.slots[0].count == 5u && inv.slots[1].count == 2u);
    CK("add invalid", zcsr_open_world_inventory_add(&inv, 0u, 1u, 1u) == ZCSR_OW_INVENTORY_ERR_ARGUMENT);
    CK("remove 3", zcsr_open_world_inventory_remove(&inv, 5u, 3u) == ZCSR_OW_INVENTORY_OK);
    CK("total 4", zcsr_open_world_inventory_count(&inv, 5u) == 4u);
    CK("remove too many rejected",
       zcsr_open_world_inventory_remove(&inv, 5u, 99u) == ZCSR_OW_INVENTORY_ERR_NOT_FOUND);
    CK("split slot 0", zcsr_open_world_inventory_split(&inv, 0u, 2u, &new_index) == ZCSR_OW_INVENTORY_OK);
    CK("split new slot 1", new_index == 1u && inv.slots[1].count == 2u && inv.slots[0].count == 2u);
    CK("split too much rejected",
       zcsr_open_world_inventory_split(&inv, 0u, 2u, &new_index) == ZCSR_OW_INVENTORY_ERR_RANGE);
    CK("merge back", zcsr_open_world_inventory_merge(&inv, 1u, 0u) == ZCSR_OW_INVENTORY_OK);
    CK("merged slot 1 empty", inv.slots[1].item_id == 0u && inv.slots[0].count == 4u);
    CK("add other item", zcsr_open_world_inventory_add(&inv, 9u, 3u, 10u) == ZCSR_OW_INVENTORY_OK);
    CK("other item in slot 1", inv.slots[1].item_id == 9u && inv.slots[1].count == 3u);
    CK("merge wrong type rejected",
       zcsr_open_world_inventory_merge(&inv, 1u, 0u) == ZCSR_OW_INVENTORY_ERR_TYPE);
    CK("fill remaining rejected",
       zcsr_open_world_inventory_add(&inv, 11u, 100u, 10u) == ZCSR_OW_INVENTORY_ERR_FULL);
    printf("open_world_inventory: %s (%d failures)\n", fails == 0 ? "PASS" : "FAIL", fails);
    return fails == 0 ? 0 : 1;
}
