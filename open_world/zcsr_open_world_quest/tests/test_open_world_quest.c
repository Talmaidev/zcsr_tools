/* test_open_world_quest.c — quest pack contract. */
#include "zcsr_open_world_quest.h"

#include <stdio.h>

static int fails = 0;
#define CK(label, cond) do { if (!(cond)) { printf("FAIL: %s\n", label); fails++; } } while (0)

int main(void) {
    zcsr_QuestLog log;
    const zcsr_QuestDef *q;
    uint32_t prereq = 1u;
    zcsr_open_world_quest_init(&log);
    /* quest 1: 2 steps, no prereq */
    CK("add q1", zcsr_open_world_quest_add(&log, 1u, NULL, 0u, 2u));
    q = zcsr_open_world_quest_find(&log, 1u);
    CK("q1 available", q && q->state == ZCSR_OW_QUEST_AVAILABLE);
    /* quest 2 requires quest 1 */
    CK("add q2", zcsr_open_world_quest_add(&log, 2u, &prereq, 1u, 1u));
    q = zcsr_open_world_quest_find(&log, 2u);
    CK("q2 locked", q && q->state == ZCSR_OW_QUEST_LOCKED);
    CK("q2 accept rejected", !zcsr_open_world_quest_accept(&log, 2u));
    CK("dup rejected", !zcsr_open_world_quest_add(&log, 1u, NULL, 0u, 1u));
    CK("missing prereq rejected", !zcsr_open_world_quest_add(&log, 3u, &(uint32_t){99u}, 1u, 1u));
    CK("zero steps rejected", !zcsr_open_world_quest_add(&log, 4u, NULL, 0u, 0u));
    /* accept + step ordering */
    CK("accept q1", zcsr_open_world_quest_accept(&log, 1u));
    CK("step 1 out of order rejected", !zcsr_open_world_quest_complete_step(&log, 1u, 1u));
    CK("step 0", zcsr_open_world_quest_complete_step(&log, 1u, 0u));
    CK("step 0 done", zcsr_open_world_quest_step_done(&log, 1u, 0u));
    CK("repeat step 0 rejected", !zcsr_open_world_quest_complete_step(&log, 1u, 0u));
    CK("submit early rejected", !zcsr_open_world_quest_submit(&log, 1u));
    CK("step 1", zcsr_open_world_quest_complete_step(&log, 1u, 1u));
    q = zcsr_open_world_quest_find(&log, 1u);
    CK("q1 ready", q->state == ZCSR_OW_QUEST_READY);
    CK("submit q1", zcsr_open_world_quest_submit(&log, 1u));
    q = zcsr_open_world_quest_find(&log, 1u);
    CK("q1 completed", q->state == ZCSR_OW_QUEST_COMPLETED);
    /* q2 unlocked after q1 completed */
    q = zcsr_open_world_quest_find(&log, 2u);
    CK("q2 available", q->state == ZCSR_OW_QUEST_AVAILABLE);
    CK("accept q2", zcsr_open_world_quest_accept(&log, 2u));
    CK("q2 step", zcsr_open_world_quest_complete_step(&log, 2u, 0u));
    CK("q2 submit", zcsr_open_world_quest_submit(&log, 2u));
    printf("open_world_quest: %s (%d failures)\n", fails == 0 ? "PASS" : "FAIL", fails);
    return fails == 0 ? 0 : 1;
}
