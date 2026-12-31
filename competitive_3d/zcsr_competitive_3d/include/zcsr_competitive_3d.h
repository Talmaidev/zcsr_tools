#ifndef ZCSR_COMPETITIVE_3D_H
#define ZCSR_COMPETITIVE_3D_H
/* zcsr_tools / competitive_3d / zcsr_competitive_3d — competitive 3D match
 * domain pack.
 *
 * Fixed-storage C17 match state machine: round timer, teams/member slots,
 * alive/down/respawn countdown, team score, objective ownership/contest/progress
 * and an event ring. No networking, damage formulas or rigid-body physics.
 * 竞技 3D 对局领域包：回合状态机、队伍/成员槽位、存活/阵亡、复活倒计时、
 * 比分、目标点归属/争夺/进度与事件环；不含网络同步、伤害公式或刚体物理。 */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZCSR_COMPETITIVE_3D_MAX_TEAMS 4u
#define ZCSR_COMPETITIVE_3D_MAX_MEMBERS_PER_TEAM 8u
#define ZCSR_COMPETITIVE_3D_MAX_OBJECTIVES 8u
#define ZCSR_COMPETITIVE_3D_MAX_EVENTS 64u
#define ZCSR_COMPETITIVE_3D_NO_TEAM 0xFFu

typedef enum zcsr_Competitive3DEventKind {
    ZCSR_C3D_EVENT_ROUND_START = 0,
    ZCSR_C3D_EVENT_ROUND_END,
    ZCSR_C3D_EVENT_SCORE,
    ZCSR_C3D_EVENT_MEMBER_DOWN,
    ZCSR_C3D_EVENT_MEMBER_RESPAWNED,
    ZCSR_C3D_EVENT_OBJECTIVE_CONTESTED,
    ZCSR_C3D_EVENT_OBJECTIVE_PROGRESS,
    ZCSR_C3D_EVENT_OBJECTIVE_CAPTURED
} zcsr_Competitive3DEventKind;

typedef struct zcsr_Competitive3DEvent {
    zcsr_Competitive3DEventKind kind;
    uint32_t team;
    uint32_t slot_or_objective;
    uint32_t value;
} zcsr_Competitive3DEvent;

typedef struct zcsr_Competitive3DObjective {
    bool enabled;
    uint8_t owner;       /* team index, or ZCSR_COMPETITIVE_3D_NO_TEAM */
    uint8_t capturing;   /* team currently capturing, or NO_TEAM */
    bool contested;      /* two or more teams present -> progress frozen */
    float progress;      /* 0..1 for the capturing team */
} zcsr_Competitive3DObjective;

typedef struct zcsr_Competitive3DState {
    uint32_t team_count;
    uint32_t team_scores[ZCSR_COMPETITIVE_3D_MAX_TEAMS];
    bool member_alive[ZCSR_COMPETITIVE_3D_MAX_TEAMS][ZCSR_COMPETITIVE_3D_MAX_MEMBERS_PER_TEAM];
    float member_respawn[ZCSR_COMPETITIVE_3D_MAX_TEAMS][ZCSR_COMPETITIVE_3D_MAX_MEMBERS_PER_TEAM];
    uint32_t member_deaths[ZCSR_COMPETITIVE_3D_MAX_TEAMS][ZCSR_COMPETITIVE_3D_MAX_MEMBERS_PER_TEAM];
    float respawn_seconds;
    float capture_seconds;
    float round_time_left;
    uint32_t round_index;
    bool round_active;
    zcsr_Competitive3DObjective objectives[ZCSR_COMPETITIVE_3D_MAX_OBJECTIVES];
    zcsr_Competitive3DEvent events[ZCSR_COMPETITIVE_3D_MAX_EVENTS];
    uint32_t event_count;
    uint32_t event_next;
    uint32_t dropped_count;
} zcsr_Competitive3DState;

/* team_count is clamped to 2..4; every member starts alive; all objectives
 * start disabled and unowned; the round starts immediately. */
void zcsr_competitive_3d_init(zcsr_Competitive3DState *state, uint32_t team_count,
                              float round_seconds, float respawn_seconds,
                              float capture_seconds);

/* Advance respawn countdowns and the round timer; returns round_active. */
bool zcsr_competitive_3d_tick(zcsr_Competitive3DState *state, float delta_seconds);

bool zcsr_competitive_3d_mark_down(zcsr_Competitive3DState *state, uint32_t team,
                                   uint32_t slot);
bool zcsr_competitive_3d_revive(zcsr_Competitive3DState *state, uint32_t team, uint32_t slot);
float zcsr_competitive_3d_respawn_remaining(const zcsr_Competitive3DState *state, uint32_t team,
                                            uint32_t slot);
bool zcsr_competitive_3d_member_is_alive(const zcsr_Competitive3DState *state, uint32_t team,
                                         uint32_t slot);
/* Adds points to the team score (only while the round is active). */
bool zcsr_competitive_3d_add_score(zcsr_Competitive3DState *state, uint32_t team,
                                   uint32_t points);

bool zcsr_competitive_3d_objective_enable(zcsr_Competitive3DState *state, uint32_t index,
                                          bool enabled);
/* Report how many alive members of each team stand in the objective zone.
 * Exactly one team -> captures (progress += dt / capture_seconds, completes at
 * 1 -> owner = team, progress resets); two or more -> contested (progress
 * frozen); nobody -> capturing cleared, progress resets to 0. */
bool zcsr_competitive_3d_objective_update(zcsr_Competitive3DState *state, uint32_t index,
                                          const uint32_t *team_counts, uint32_t team_count,
                                          float delta_seconds);
const zcsr_Competitive3DObjective *zcsr_competitive_3d_objective_get(
    const zcsr_Competitive3DState *state, uint32_t index);

uint32_t zcsr_competitive_3d_event_count(const zcsr_Competitive3DState *state);
bool zcsr_competitive_3d_event_get(const zcsr_Competitive3DState *state, uint32_t index,
                                   zcsr_Competitive3DEvent *out_event);

#ifdef __cplusplus
}
#endif
#endif /* ZCSR_COMPETITIVE_3D_H */
