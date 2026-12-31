/* zcsr_tools / open_world / zcsr_open_world_party — implementation. */
#include "zcsr_open_world_party.h"

#include <string.h>

void zcsr_open_world_party_init(zcsr_Party *party) {
    if (!party) return;
    memset(party, 0, sizeof(*party));
}

bool zcsr_open_world_party_add(zcsr_Party *party, uint32_t member_id) {
    uint32_t i;
    if (!party || member_id == 0u) return false;
    for (i = 0u; i < party->count; i++) {
        if (party->members[i] == member_id) return false;
    }
    if (party->count >= ZCSR_OW_PARTY_MAX_MEMBERS) return false;
    party->members[party->count++] = member_id;
    return true;
}

bool zcsr_open_world_party_remove(zcsr_Party *party, uint32_t member_id) {
    uint32_t i, j;
    if (!party || member_id == 0u) return false;
    for (i = 0u; i < party->count; i++) {
        if (party->members[i] == member_id) {
            bool was_active = (i == party->active_index);
            for (j = i; j + 1u < party->count; j++) party->members[j] = party->members[j + 1u];
            party->count--;
            party->members[party->count] = 0u;
            if (party->count == 0u) {
                party->active_index = 0u;
            } else if (was_active) {
                party->active_index %= party->count;
            } else if (i < party->active_index) {
                party->active_index--;
            }
            return true;
        }
    }
    return false;
}

bool zcsr_open_world_party_contains(const zcsr_Party *party, uint32_t member_id) {
    uint32_t i;
    if (!party || member_id == 0u) return false;
    for (i = 0u; i < party->count; i++) {
        if (party->members[i] == member_id) return true;
    }
    return false;
}

bool zcsr_open_world_party_set_active(zcsr_Party *party, uint32_t member_id) {
    uint32_t i;
    if (!party || member_id == 0u) return false;
    for (i = 0u; i < party->count; i++) {
        if (party->members[i] == member_id) {
            party->active_index = i;
            return true;
        }
    }
    return false;
}

bool zcsr_open_world_party_switch_next(zcsr_Party *party) {
    if (!party || party->count == 0u) return false;
    party->active_index = (party->active_index + 1u) % party->count;
    return true;
}

uint32_t zcsr_open_world_party_active(const zcsr_Party *party) {
    if (!party || party->count == 0u || party->active_index >= party->count) return 0u;
    return party->members[party->active_index];
}
