/* test_open_world_party.c — party pack contract. */
#include "zcsr_open_world_party.h"

#include <stdio.h>

static int fails = 0;
#define CK(label, cond) do { if (!(cond)) { printf("FAIL: %s\n", label); fails++; } } while (0)

int main(void) {
    zcsr_Party p;
    zcsr_open_world_party_init(&p);
    CK("empty active 0", zcsr_open_world_party_active(&p) == 0u);
    CK("add 10", zcsr_open_world_party_add(&p, 10u));
    CK("add 20", zcsr_open_world_party_add(&p, 20u));
    CK("add 30", zcsr_open_world_party_add(&p, 30u));
    CK("dup rejected", !zcsr_open_world_party_add(&p, 20u));
    CK("active first", zcsr_open_world_party_active(&p) == 10u);
    CK("switch next", zcsr_open_world_party_switch_next(&p) &&
                      zcsr_open_world_party_active(&p) == 20u);
    CK("set active 30", zcsr_open_world_party_set_active(&p, 30u) &&
                        zcsr_open_world_party_active(&p) == 30u);
    CK("set missing rejected", !zcsr_open_world_party_set_active(&p, 99u));
    CK("remove inactive", zcsr_open_world_party_remove(&p, 10u) &&
                          zcsr_open_world_party_active(&p) == 30u);
    CK("remove active", zcsr_open_world_party_remove(&p, 30u) &&
                        zcsr_open_world_party_active(&p) == 20u);
    CK("add 40", zcsr_open_world_party_add(&p, 40u));
    CK("switch wraps", zcsr_open_world_party_switch_next(&p) &&
                       zcsr_open_world_party_active(&p) == 40u);
    CK("remove last two", zcsr_open_world_party_remove(&p, 40u) &&
                          zcsr_open_world_party_remove(&p, 20u));
    CK("empty again", p.count == 0u && zcsr_open_world_party_active(&p) == 0u);
    printf("open_world_party: %s (%d failures)\n", fails == 0 ? "PASS" : "FAIL", fails);
    return fails == 0 ? 0 : 1;
}
