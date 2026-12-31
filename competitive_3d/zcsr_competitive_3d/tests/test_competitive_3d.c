/* test_competitive_3d.c — competitive_3d contract (§12.5). */
#include "zcsr_competitive_3d.h"

#include <math.h>
#include <stdio.h>

static int fails = 0;
#define CK(label, cond) do { if (!(cond)) { printf("FAIL: %s\n", label); fails++; } } while (0)

int main(void) {
    zcsr_Competitive3DState s;
    zcsr_Competitive3DEvent ev;
    uint32_t counts[2];
    const zcsr_Competitive3DObjective *obj;
    zcsr_competitive_3d_init(&s, 2u, 10.0f, 3.0f, 5.0f);
    CK("two teams", s.team_count == 2u && s.round_active);
    CK("members alive", zcsr_competitive_3d_member_is_alive(&s, 0u, 0u) &&
                        zcsr_competitive_3d_member_is_alive(&s, 1u, 0u));
    /* round timer and end */
    CK("tick 4s active", zcsr_competitive_3d_tick(&s, 4.0f) && fabsf(s.round_time_left - 6.0f) < 1e-4f);
    /* down + respawn countdown */
    CK("mark down", zcsr_competitive_3d_mark_down(&s, 0u, 1u));
    CK("dead after down", !zcsr_competitive_3d_member_is_alive(&s, 0u, 1u));
    CK("respawn timer 3", fabsf(zcsr_competitive_3d_respawn_remaining(&s, 0u, 1u) - 3.0f) < 1e-4f);
    CK("double down rejected", !zcsr_competitive_3d_mark_down(&s, 0u, 1u));
    zcsr_competitive_3d_tick(&s, 1.5f);
    CK("still dead", !zcsr_competitive_3d_member_is_alive(&s, 0u, 1u));
    CK("timer 1.5", fabsf(zcsr_competitive_3d_respawn_remaining(&s, 0u, 1u) - 1.5f) < 1e-4f);
    zcsr_competitive_3d_tick(&s, 1.6f);
    CK("respawned", zcsr_competitive_3d_member_is_alive(&s, 0u, 1u));
    CK("respawn event", zcsr_competitive_3d_event_get(&s, zcsr_competitive_3d_event_count(&s) - 1u, &ev) &&
                        ev.kind == ZCSR_C3D_EVENT_MEMBER_RESPAWNED && ev.team == 0u && ev.slot_or_objective == 1u);
    /* score */
    CK("score", zcsr_competitive_3d_add_score(&s, 1u, 5u) && s.team_scores[1] == 5u);
    /* objective capture */
    CK("enable obj", zcsr_competitive_3d_objective_enable(&s, 0u, true));
    counts[0] = 2u; counts[1] = 0u;
    CK("progress", zcsr_competitive_3d_objective_update(&s, 0u, counts, 2u, 2.5f));
    obj = zcsr_competitive_3d_objective_get(&s, 0u);
    CK("half captured", obj && fabsf(obj->progress - 0.5f) < 1e-4f && obj->capturing == 0u);
    /* contested freezes progress */
    counts[0] = 2u; counts[1] = 1u;
    CK("contested", zcsr_competitive_3d_objective_update(&s, 0u, counts, 2u, 2.5f));
    CK("progress frozen", fabsf(obj->progress - 0.5f) < 1e-4f && obj->contested);
    CK("contested event", zcsr_competitive_3d_event_get(&s, zcsr_competitive_3d_event_count(&s) - 1u, &ev) &&
                          ev.kind == ZCSR_C3D_EVENT_OBJECTIVE_CONTESTED);
    /* finish capture */
    counts[0] = 1u; counts[1] = 0u;
    CK("finish", zcsr_competitive_3d_objective_update(&s, 0u, counts, 2u, 3.0f));
    CK("owned by team 0", obj->owner == 0u && !obj->contested &&
                          obj->capturing == ZCSR_COMPETITIVE_3D_NO_TEAM);
    CK("captured event", zcsr_competitive_3d_event_get(&s, zcsr_competitive_3d_event_count(&s) - 1u, &ev) &&
                         ev.kind == ZCSR_C3D_EVENT_OBJECTIVE_CAPTURED && ev.team == 0u);
    /* empty zone resets */
    CK("enable obj 1", zcsr_competitive_3d_objective_enable(&s, 1u, true));
    counts[0] = 1u; counts[1] = 0u;
    zcsr_competitive_3d_objective_update(&s, 1u, counts, 2u, 1.0f);
    counts[0] = 0u; counts[1] = 0u;
    zcsr_competitive_3d_objective_update(&s, 1u, counts, 2u, 1.0f);
    obj = zcsr_competitive_3d_objective_get(&s, 1u);
    CK("empty zone resets progress", obj->progress == 0.0f &&
                                     obj->capturing == ZCSR_COMPETITIVE_3D_NO_TEAM);
    /* round ends; score and objective updates rejected afterwards */
    CK("tick to end", !zcsr_competitive_3d_tick(&s, 20.0f));
    CK("round ended event", zcsr_competitive_3d_event_get(&s, zcsr_competitive_3d_event_count(&s) - 1u, &ev) &&
                            ev.kind == ZCSR_C3D_EVENT_ROUND_END);
    CK("no score after end", !zcsr_competitive_3d_add_score(&s, 0u, 1u));
    counts[0] = 1u; counts[1] = 0u;
    CK("no capture after end", !zcsr_competitive_3d_objective_update(&s, 0u, counts, 2u, 1.0f));
    /* three-team match is supported */
    zcsr_competitive_3d_init(&s, 3u, 60.0f, 2.0f, 4.0f);
    CK("three teams", s.team_count == 3u && zcsr_competitive_3d_member_is_alive(&s, 2u, 7u));
    printf("competitive_3d: %s (%d failures)\n", fails == 0 ? "PASS" : "FAIL", fails);
    return fails == 0 ? 0 : 1;
}
