#ifndef ZCSR_TOWER_DEFENSE_H
#define ZCSR_TOWER_DEFENSE_H
/* zcsr_tools / tower_defense: tower-defense-specific module.
 * It keeps only the wave scheduling and lane clamp shared by tower defenses;
 * board geometry and occupancy are provided independently by
 * common/zcsr_game_two_dimensional for the caller to use directly. This layer
 * does not wrap them a second time or copy the shared 2D implementation.
 * zcsr_tools / tower_defense：塔防大类独立模块。
 * 只保留塔防重复实现的波次调度与 lane 限制；棋盘几何和占用由
 * common/zcsr_game_two_dimensional 独立提供，调用方按需直接使用，
 * 本层不做二次包装，也不复制公共 2D 实现。 */
#include <stdbool.h>
#include <stdint.h>

#include "zcsr_game_two_dimensional.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ZCSR_TOWER_DEFENSE_MAXIMUM_WAVES 128u

/* Clamp the caller-provided lane to [0, lane_count - 1]; returns 0 when lane_count is 0. */
int32_t zcsr_tower_defense_lane_clamp(uint32_t lane_count, int32_t lane);

typedef struct {
    float delay_seconds;    /* wait from wave entry to the first unit */
    float interval_seconds; /* spawn interval between units in the same wave */
    uint32_t unit_count;    /* total unit count in this wave */
    uint32_t unit_kind;     /* spawn kind defined by the caller; 0 means invalid */
} zcsr_tower_defense_wave;

typedef struct {
    zcsr_tower_defense_wave waves[ZCSR_TOWER_DEFENSE_MAXIMUM_WAVES];
    uint32_t wave_count;
    uint32_t current_wave_index;
    uint32_t spawned_in_current_wave;
    float time_until_next_spawn_seconds;
    bool running;
    bool complete;
} zcsr_tower_defense_wave_schedule;

typedef struct {
    uint32_t wave_index;
    uint32_t unit_kind;
    uint32_t spawned_index;
} zcsr_tower_defense_spawn;

/* Initialize an empty wave table. */
void zcsr_tower_defense_wave_schedule_initialize(
    zcsr_tower_defense_wave_schedule* schedule);

/* Append a wave; order is fixed and waves cannot jump the queue. Returns
 * false for invalid arguments or a full capacity. */
bool zcsr_tower_defense_wave_schedule_add_wave(
    zcsr_tower_defense_wave_schedule* schedule,
    float delay_seconds,
    float interval_seconds,
    uint32_t unit_count,
    uint32_t unit_kind);

/* Restart from the first wave; the first wave's delay is the initial wait. */
void zcsr_tower_defense_wave_schedule_reset(
    zcsr_tower_defense_wave_schedule* schedule);

/* Advance time and produce at most one spawn event; returns true when
 * out_spawn is valid. The caller may call in a loop each frame until it
 * returns false, to handle large dt or zero interval. */
bool zcsr_tower_defense_wave_schedule_step_seconds(
    zcsr_tower_defense_wave_schedule* schedule,
    float delta_seconds,
    zcsr_tower_defense_spawn* out_spawn);

/* All waves finished and the last unit has spawned. */
bool zcsr_tower_defense_wave_schedule_is_complete(
    const zcsr_tower_defense_wave_schedule* schedule);

/* ---- Placement: reuses common/zcsr_game_two_dimensional ---------------- */
typedef enum zcsr_tower_defense_place_result {
    ZCSR_TD_PLACE_OK = 0,
    ZCSR_TD_PLACE_INVALID,   /* bad arguments / outside board */
    ZCSR_TD_PLACE_BLOCKED,   /* cell marked not buildable */
    ZCSR_TD_PLACE_OCCUPIED,  /* cell already holds a tower */
    ZCSR_TD_PLACE_COST       /* not enough gold */
} zcsr_tower_defense_place_result;

/* blocked is an optional rows x stride byte mask (non-zero = not buildable);
 * it may be NULL when every cell is buildable. */
zcsr_tower_defense_place_result zcsr_tower_defense_placement_legal(
    const zcsr_game_two_dimensional_grid* grid,
    const uint8_t* blocked,
    uint32_t blocked_stride,
    float x,
    float y,
    uint32_t cost,
    uint32_t gold);

/* Validate, deduct cost from *gold, then occupy the cell with tower_kind. On
 * any rejection neither *gold nor the grid changes. */
zcsr_tower_defense_place_result zcsr_tower_defense_placement_commit(
    zcsr_game_two_dimensional_grid* grid,
    const uint8_t* blocked,
    uint32_t blocked_stride,
    float x,
    float y,
    uint32_t tower_kind,
    uint32_t cost,
    uint32_t* gold);

/* ---- Target policy ----------------------------------------------------- */
typedef enum zcsr_tower_defense_target_policy {
    ZCSR_TD_TARGET_FIRST = 0,  /* largest path_progress */
    ZCSR_TD_TARGET_LAST,       /* smallest path_progress */
    ZCSR_TD_TARGET_NEAREST,    /* smallest distance */
    ZCSR_TD_TARGET_STRONGEST,  /* largest hp */
    ZCSR_TD_TARGET_WEAKEST     /* smallest hp */
} zcsr_tower_defense_target_policy;

typedef struct zcsr_tower_defense_target_candidate {
    uint32_t id;
    float x;
    float y;
    float path_progress; /* 0..1 */
    float hp;
    float distance;
} zcsr_tower_defense_target_candidate;

/* Deterministic selection; ties keep the lowest array index. */
bool zcsr_tower_defense_select_target(
    zcsr_tower_defense_target_policy policy,
    const zcsr_tower_defense_target_candidate* candidates,
    uint32_t count,
    uint32_t* out_index);

/* ---- Path progress / arrival ------------------------------------------ */
typedef struct zcsr_tower_defense_path_progress {
    uint32_t segment_index;
    float segment_t;      /* 0..1 within the segment */
    float total_progress; /* 0..1 by arc length */
    float x;
    float y;
    bool arrived;
} zcsr_tower_defense_path_progress;

/* waypoints_xy is 2*waypoint_count floats; requires >= 2 waypoints and a
 * positive total length. travelled_distance is clamped to [0, total]. */
bool zcsr_tower_defense_path_evaluate(
    const float* waypoints_xy,
    uint32_t waypoint_count,
    float travelled_distance,
    zcsr_tower_defense_path_progress* out_progress);

/* ---- Upgrade / sell gating -------------------------------------------- */
typedef struct zcsr_tower_defense_tower {
    uint32_t kind;
    uint32_t level;             /* 0 = sold / empty, starts at 1 */
    uint32_t total_spent;       /* purchase + upgrades spent */
    uint32_t next_upgrade_cost; /* cost of the next level */
    uint32_t refund_rate_pct;   /* 0..100 of total_spent refunded on sell */
} zcsr_tower_defense_tower;

/* Deduct next_upgrade_cost from *gold, level++, total_spent += cost.
 * Returns false (leaving tower and gold unchanged) when sold, when
 * next_upgrade_cost is 0, or when gold is insufficient. */
bool zcsr_tower_defense_tower_upgrade(zcsr_tower_defense_tower* tower, uint32_t* gold);

uint32_t zcsr_tower_defense_tower_sell_refund(const zcsr_tower_defense_tower* tower);

/* Add the refund to *gold, mark the tower sold (level 0); selling an already
 * sold tower returns false and changes nothing. */
bool zcsr_tower_defense_tower_sell(zcsr_tower_defense_tower* tower, uint32_t* gold,
                                   uint32_t* out_refund);

#ifdef __cplusplus
}
#endif

#endif /* ZCSR_TOWER_DEFENSE_H */
