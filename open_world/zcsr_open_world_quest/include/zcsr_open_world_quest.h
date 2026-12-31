#ifndef ZCSR_OPEN_WORLD_QUEST_H
#define ZCSR_OPEN_WORLD_QUEST_H
/* zcsr_tools / open_world / zcsr_open_world_quest — quest/step/prerequisite
 * state machine. No text storage, no UIM, no heap. */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZCSR_OW_QUEST_MAX_QUESTS 32u
#define ZCSR_OW_QUEST_MAX_STEPS 8u
#define ZCSR_OW_QUEST_MAX_PREREQS 4u

typedef enum zcsr_QuestState {
    ZCSR_OW_QUEST_LOCKED = 0,
    ZCSR_OW_QUEST_AVAILABLE,
    ZCSR_OW_QUEST_ACTIVE,
    ZCSR_OW_QUEST_READY,     /* all steps done, waiting for submit */
    ZCSR_OW_QUEST_COMPLETED
} zcsr_QuestState;

typedef struct zcsr_QuestDef {
    uint32_t quest_id;
    uint32_t prereqs[ZCSR_OW_QUEST_MAX_PREREQS];
    uint32_t prereq_count;
    uint32_t step_count;
    uint32_t next_step;
    uint32_t done_mask;
    zcsr_QuestState state;
} zcsr_QuestDef;

typedef struct zcsr_QuestLog {
    zcsr_QuestDef quests[ZCSR_OW_QUEST_MAX_QUESTS];
    uint32_t count;
} zcsr_QuestLog;

void zcsr_open_world_quest_init(zcsr_QuestLog *log);
/* prereq_ids may be NULL when prereq_count == 0; step_count must be 1..MAX. */
bool zcsr_open_world_quest_add(zcsr_QuestLog *log, uint32_t quest_id,
                               const uint32_t *prereq_ids, uint32_t prereq_count,
                               uint32_t step_count);
const zcsr_QuestDef *zcsr_open_world_quest_find(const zcsr_QuestLog *log, uint32_t quest_id);
/* Recompute LOCKED/AVAILABLE for quests that are not active/ready/completed. */
void zcsr_open_world_quest_refresh(zcsr_QuestLog *log);
/* Accept an AVAILABLE quest (all prerequisites COMPLETED) -> ACTIVE. */
bool zcsr_open_world_quest_accept(zcsr_QuestLog *log, uint32_t quest_id);
/* Complete step_index (must be the current step) -> advances; last step ->
 * READY. */
bool zcsr_open_world_quest_complete_step(zcsr_QuestLog *log, uint32_t quest_id,
                                         uint32_t step_index);
/* Submit a READY quest -> COMPLETED, then refresh dependants. */
bool zcsr_open_world_quest_submit(zcsr_QuestLog *log, uint32_t quest_id);
bool zcsr_open_world_quest_step_done(const zcsr_QuestLog *log, uint32_t quest_id,
                                     uint32_t step_index);

#ifdef __cplusplus
}
#endif
#endif /* ZCSR_OPEN_WORLD_QUEST_H */
