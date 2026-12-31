#ifndef ZCSR_OPEN_WORLD_PARTY_H
#define ZCSR_OPEN_WORLD_PARTY_H
/* zcsr_tools / open_world / zcsr_open_world_party — single-player party and
 * active character switching. Completely separate from the
 * competitive_3d team/score system. Fixed storage, no heap. */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZCSR_OW_PARTY_MAX_MEMBERS 4u

typedef struct zcsr_Party {
    uint32_t members[ZCSR_OW_PARTY_MAX_MEMBERS];
    uint32_t count;
    uint32_t active_index; /* valid when count > 0 */
} zcsr_Party;

void zcsr_open_world_party_init(zcsr_Party *party);
bool zcsr_open_world_party_add(zcsr_Party *party, uint32_t member_id);
bool zcsr_open_world_party_remove(zcsr_Party *party, uint32_t member_id);
bool zcsr_open_world_party_contains(const zcsr_Party *party, uint32_t member_id);
bool zcsr_open_world_party_set_active(zcsr_Party *party, uint32_t member_id);
bool zcsr_open_world_party_switch_next(zcsr_Party *party);
uint32_t zcsr_open_world_party_active(const zcsr_Party *party); /* 0 = empty */

#ifdef __cplusplus
}
#endif
#endif /* ZCSR_OPEN_WORLD_PARTY_H */
