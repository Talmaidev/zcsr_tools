/* zcsr_tools / competitive_3d / zcsr_competitive_3d — implementation. */
#include "zcsr_competitive_3d.h"

#include <math.h>
#include <string.h>

static void c3d_event_push(zcsr_Competitive3DState *s, zcsr_Competitive3DEventKind kind,
                           uint32_t team, uint32_t slot_or_objective, uint32_t value) {
    zcsr_Competitive3DEvent ev;
    ev.kind = kind;
    ev.team = team;
    ev.slot_or_objective = slot_or_objective;
    ev.value = value;
    if (s->event_count >= ZCSR_COMPETITIVE_3D_MAX_EVENTS) {
        s->dropped_count++;
        return;
    }
    s->events[s->event_next] = ev;
    s->event_next = (s->event_next + 1u) % ZCSR_COMPETITIVE_3D_MAX_EVENTS;
    s->event_count++;
}

void zcsr_competitive_3d_init(zcsr_Competitive3DState *state, uint32_t team_count,
                              float round_seconds, float respawn_seconds,
                              float capture_seconds) {
    uint32_t t, m, o;
    if (!state) return;
    memset(state, 0, sizeof(*state));
    if (team_count < 2u) team_count = 2u;
    if (team_count > ZCSR_COMPETITIVE_3D_MAX_TEAMS) team_count = ZCSR_COMPETITIVE_3D_MAX_TEAMS;
    state->team_count = team_count;
    state->respawn_seconds = isfinite(respawn_seconds) && respawn_seconds > 0.0f
                                 ? respawn_seconds : 3.0f;
    state->capture_seconds = isfinite(capture_seconds) && capture_seconds > 0.0f
                                 ? capture_seconds : 5.0f;
    state->round_time_left = isfinite(round_seconds) && round_seconds > 0.0f
                                 ? round_seconds : 60.0f;
    state->round_index = 1u;
    state->round_active = true;
    for (t = 0u; t < ZCSR_COMPETITIVE_3D_MAX_TEAMS; t++) {
        for (m = 0u; m < ZCSR_COMPETITIVE_3D_MAX_MEMBERS_PER_TEAM; m++) {
            state->member_alive[t][m] = t < team_count;
        }
    }
    for (o = 0u; o < ZCSR_COMPETITIVE_3D_MAX_OBJECTIVES; o++) {
        state->objectives[o].enabled = false;
        state->objectives[o].owner = (uint8_t)ZCSR_COMPETITIVE_3D_NO_TEAM;
        state->objectives[o].capturing = (uint8_t)ZCSR_COMPETITIVE_3D_NO_TEAM;
        state->objectives[o].progress = 0.0f;
    }
    c3d_event_push(state, ZCSR_C3D_EVENT_ROUND_START, 0u, 0u, state->round_index);
}

bool zcsr_competitive_3d_tick(zcsr_Competitive3DState *state, float delta_seconds) {
    uint32_t t, m;
    if (!state) return false;
    if (!isfinite(delta_seconds) || delta_seconds < 0.0f) return state->round_active;
    for (t = 0u; t < state->team_count; t++) {
        for (m = 0u; m < ZCSR_COMPETITIVE_3D_MAX_MEMBERS_PER_TEAM; m++) {
            if (state->member_alive[t][m]) continue;
            if (state->member_respawn[t][m] > 0.0f) {
                state->member_respawn[t][m] -= delta_seconds;
                if (state->member_respawn[t][m] <= 0.0f) {
                    state->member_respawn[t][m] = 0.0f;
                    state->member_alive[t][m] = true;
                    c3d_event_push(state, ZCSR_C3D_EVENT_MEMBER_RESPAWNED, t, m, 0u);
                }
            }
        }
    }
    if (state->round_active) {
        state->round_time_left -= delta_seconds;
        if (state->round_time_left <= 0.0f) {
            state->round_time_left = 0.0f;
            state->round_active = false;
            c3d_event_push(state, ZCSR_C3D_EVENT_ROUND_END, 0u, 0u, state->round_index);
        }
    }
    return state->round_active;
}

bool zcsr_competitive_3d_mark_down(zcsr_Competitive3DState *state, uint32_t team,
                                   uint32_t slot) {
    if (!state || team >= state->team_count ||
        slot >= ZCSR_COMPETITIVE_3D_MAX_MEMBERS_PER_TEAM) return false;
    if (!state->member_alive[team][slot]) return false;
    state->member_alive[team][slot] = false;
    state->member_deaths[team][slot]++;
    state->member_respawn[team][slot] = state->respawn_seconds;
    c3d_event_push(state, ZCSR_C3D_EVENT_MEMBER_DOWN, team, slot, 0u);
    return true;
}

bool zcsr_competitive_3d_revive(zcsr_Competitive3DState *state, uint32_t team, uint32_t slot) {
    if (!state || team >= state->team_count ||
        slot >= ZCSR_COMPETITIVE_3D_MAX_MEMBERS_PER_TEAM) return false;
    if (state->member_alive[team][slot]) return false;
    state->member_alive[team][slot] = true;
    state->member_respawn[team][slot] = 0.0f;
    c3d_event_push(state, ZCSR_C3D_EVENT_MEMBER_RESPAWNED, team, slot, 1u);
    return true;
}

float zcsr_competitive_3d_respawn_remaining(const zcsr_Competitive3DState *state, uint32_t team,
                                            uint32_t slot) {
    if (!state || team >= state->team_count ||
        slot >= ZCSR_COMPETITIVE_3D_MAX_MEMBERS_PER_TEAM) return 0.0f;
    return state->member_respawn[team][slot];
}

bool zcsr_competitive_3d_member_is_alive(const zcsr_Competitive3DState *state, uint32_t team,
                                         uint32_t slot) {
    if (!state || team >= state->team_count ||
        slot >= ZCSR_COMPETITIVE_3D_MAX_MEMBERS_PER_TEAM) return false;
    return state->member_alive[team][slot];
}

bool zcsr_competitive_3d_add_score(zcsr_Competitive3DState *state, uint32_t team,
                                   uint32_t points) {
    if (!state || team >= state->team_count || !state->round_active) return false;
    state->team_scores[team] += points;
    c3d_event_push(state, ZCSR_C3D_EVENT_SCORE, team, 0u, points);
    return true;
}

bool zcsr_competitive_3d_objective_enable(zcsr_Competitive3DState *state, uint32_t index,
                                          bool enabled) {
    zcsr_Competitive3DObjective *o;
    if (!state || index >= ZCSR_COMPETITIVE_3D_MAX_OBJECTIVES) return false;
    o = &state->objectives[index];
    o->enabled = enabled;
    if (!enabled) {
        o->capturing = (uint8_t)ZCSR_COMPETITIVE_3D_NO_TEAM;
        o->contested = false;
        o->progress = 0.0f;
    }
    return true;
}

bool zcsr_competitive_3d_objective_update(zcsr_Competitive3DState *state, uint32_t index,
                                          const uint32_t *team_counts, uint32_t team_count,
                                          float delta_seconds) {
    zcsr_Competitive3DObjective *o;
    uint32_t t;
    int present = -1;
    uint32_t present_teams = 0u;
    if (!state || index >= ZCSR_COMPETITIVE_3D_MAX_OBJECTIVES || !team_counts ||
        !isfinite(delta_seconds) || delta_seconds < 0.0f) return false;
    if (team_count > state->team_count) team_count = state->team_count;
    o = &state->objectives[index];
    if (!o->enabled || !state->round_active) return false;
    for (t = 0u; t < team_count; t++) {
        if (team_counts[t] > 0u) {
            present_teams++;
            present = (int)t;
        }
    }
    if (present_teams >= 2u) {
        if (!o->contested) {
            o->contested = true;
            c3d_event_push(state, ZCSR_C3D_EVENT_OBJECTIVE_CONTESTED, (uint32_t)present,
                           index, present_teams);
        }
        return true;
    }
    o->contested = false;
    if (present_teams == 0u) {
        o->capturing = (uint8_t)ZCSR_COMPETITIVE_3D_NO_TEAM;
        o->progress = 0.0f;
        return true;
    }
    if (o->owner == (uint8_t)present) {
        /* Already owned by this team; nothing to capture. */
        if (o->capturing != (uint8_t)ZCSR_COMPETITIVE_3D_NO_TEAM) {
            o->capturing = (uint8_t)ZCSR_COMPETITIVE_3D_NO_TEAM;
            o->progress = 0.0f;
        }
        return true;
    }
    if (o->capturing != (uint8_t)present) {
        o->capturing = (uint8_t)present;
        o->progress = 0.0f;
    }
    o->progress += delta_seconds / state->capture_seconds;
    c3d_event_push(state, ZCSR_C3D_EVENT_OBJECTIVE_PROGRESS, (uint32_t)present, index,
                   (uint32_t)(o->progress * 1000.0f));
    if (o->progress >= 1.0f) {
        o->owner = (uint8_t)present;
        o->capturing = (uint8_t)ZCSR_COMPETITIVE_3D_NO_TEAM;
        o->progress = 0.0f;
        c3d_event_push(state, ZCSR_C3D_EVENT_OBJECTIVE_CAPTURED, (uint32_t)present, index, 0u);
    }
    return true;
}

const zcsr_Competitive3DObjective *zcsr_competitive_3d_objective_get(
    const zcsr_Competitive3DState *state, uint32_t index) {
    if (!state || index >= ZCSR_COMPETITIVE_3D_MAX_OBJECTIVES) return NULL;
    return &state->objectives[index];
}

uint32_t zcsr_competitive_3d_event_count(const zcsr_Competitive3DState *state) {
    return state ? state->event_count : 0u;
}

bool zcsr_competitive_3d_event_get(const zcsr_Competitive3DState *state, uint32_t index,
                                   zcsr_Competitive3DEvent *out_event) {
    uint32_t start, pos;
    if (!state || !out_event || index >= state->event_count) return false;
    start = (state->event_next + ZCSR_COMPETITIVE_3D_MAX_EVENTS - state->event_count) %
            ZCSR_COMPETITIVE_3D_MAX_EVENTS;
    pos = (start + index) % ZCSR_COMPETITIVE_3D_MAX_EVENTS;
    *out_event = state->events[pos];
    return true;
}
