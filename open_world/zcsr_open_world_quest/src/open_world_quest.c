/* zcsr_tools / open_world / zcsr_open_world_quest — implementation. */
#include "zcsr_open_world_quest.h"

#include <string.h>

static zcsr_QuestDef *quest_mut(zcsr_QuestLog *log, uint32_t quest_id) {
    uint32_t i;
    if (!log || quest_id == 0u) return NULL;
    for (i = 0u; i < log->count; i++) {
        if (log->quests[i].quest_id == quest_id) return &log->quests[i];
    }
    return NULL;
}

void zcsr_open_world_quest_init(zcsr_QuestLog *log) {
    if (!log) return;
    memset(log, 0, sizeof(*log));
}

bool zcsr_open_world_quest_add(zcsr_QuestLog *log, uint32_t quest_id,
                               const uint32_t *prereq_ids, uint32_t prereq_count,
                               uint32_t step_count) {
    zcsr_QuestDef *q;
    uint32_t i;
    if (!log || quest_id == 0u || step_count == 0u ||
        step_count > ZCSR_OW_QUEST_MAX_STEPS ||
        prereq_count > ZCSR_OW_QUEST_MAX_PREREQS) return false;
    if (prereq_count > 0u && !prereq_ids) return false;
    for (i = 0u; i < prereq_count; i++) {
        if (prereq_ids[i] == 0u || prereq_ids[i] == quest_id) return false;
        if (quest_mut(log, prereq_ids[i]) == NULL) return false;
    }
    if (quest_mut(log, quest_id) != NULL) return false;
    if (log->count >= ZCSR_OW_QUEST_MAX_QUESTS) return false;
    q = &log->quests[log->count++];
    memset(q, 0, sizeof(*q));
    q->quest_id = quest_id;
    q->prereq_count = prereq_count;
    for (i = 0u; i < prereq_count; i++) q->prereqs[i] = prereq_ids[i];
    q->step_count = step_count;
    q->state = ZCSR_OW_QUEST_LOCKED;
    zcsr_open_world_quest_refresh(log);
    return true;
}

const zcsr_QuestDef *zcsr_open_world_quest_find(const zcsr_QuestLog *log, uint32_t quest_id) {
    uint32_t i;
    if (!log || quest_id == 0u) return NULL;
    for (i = 0u; i < log->count; i++) {
        if (log->quests[i].quest_id == quest_id) return &log->quests[i];
    }
    return NULL;
}

void zcsr_open_world_quest_refresh(zcsr_QuestLog *log) {
    uint32_t i, k;
    if (!log) return;
    for (i = 0u; i < log->count; i++) {
        zcsr_QuestDef *q = &log->quests[i];
        bool ready = true;
        if (q->state == ZCSR_OW_QUEST_ACTIVE || q->state == ZCSR_OW_QUEST_READY ||
            q->state == ZCSR_OW_QUEST_COMPLETED) continue;
        for (k = 0u; k < q->prereq_count; k++) {
            const zcsr_QuestDef *p = zcsr_open_world_quest_find(log, q->prereqs[k]);
            if (!p || p->state != ZCSR_OW_QUEST_COMPLETED) { ready = false; break; }
        }
        q->state = ready ? ZCSR_OW_QUEST_AVAILABLE : ZCSR_OW_QUEST_LOCKED;
    }
}

bool zcsr_open_world_quest_accept(zcsr_QuestLog *log, uint32_t quest_id) {
    zcsr_QuestDef *q;
    zcsr_open_world_quest_refresh(log);
    q = quest_mut(log, quest_id);
    if (!q || q->state != ZCSR_OW_QUEST_AVAILABLE) return false;
    q->state = ZCSR_OW_QUEST_ACTIVE;
    q->next_step = 0u;
    q->done_mask = 0u;
    return true;
}

bool zcsr_open_world_quest_complete_step(zcsr_QuestLog *log, uint32_t quest_id,
                                         uint32_t step_index) {
    zcsr_QuestDef *q = quest_mut(log, quest_id);
    if (!q || q->state != ZCSR_OW_QUEST_ACTIVE) return false;
    if (step_index >= q->step_count || step_index != q->next_step) return false;
    q->done_mask |= 1u << step_index;
    q->next_step++;
    if (q->next_step >= q->step_count) q->state = ZCSR_OW_QUEST_READY;
    return true;
}

bool zcsr_open_world_quest_submit(zcsr_QuestLog *log, uint32_t quest_id) {
    zcsr_QuestDef *q = quest_mut(log, quest_id);
    if (!q || q->state != ZCSR_OW_QUEST_READY) return false;
    q->state = ZCSR_OW_QUEST_COMPLETED;
    zcsr_open_world_quest_refresh(log);
    return true;
}

bool zcsr_open_world_quest_step_done(const zcsr_QuestLog *log, uint32_t quest_id,
                                     uint32_t step_index) {
    const zcsr_QuestDef *q = zcsr_open_world_quest_find(log, quest_id);
    if (!q || step_index >= q->step_count) return false;
    return (q->done_mask & (1u << step_index)) != 0u;
}
