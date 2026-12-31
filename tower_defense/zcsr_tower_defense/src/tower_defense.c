#include "zcsr_tower_defense.h"
#include <math.h>

#include <string.h>

int32_t zcsr_tower_defense_lane_clamp(uint32_t lane_count, int32_t lane) {
    if (lane_count == 0u) return 0;
    if (lane < 0) return 0;
    if ((uint32_t)lane >= lane_count) return (int32_t)(lane_count - 1u);
    return lane;
}

void zcsr_tower_defense_wave_schedule_initialize(
    zcsr_tower_defense_wave_schedule* schedule) {
    if (!schedule) return;
    memset(schedule, 0, sizeof *schedule);
    schedule->complete = true;
}

bool zcsr_tower_defense_wave_schedule_add_wave(
    zcsr_tower_defense_wave_schedule* schedule,
    float delay_seconds,
    float interval_seconds,
    uint32_t unit_count,
    uint32_t unit_kind) {
    zcsr_tower_defense_wave* wave;

    if (!schedule) return false;
    if (schedule->wave_count >= ZCSR_TOWER_DEFENSE_MAXIMUM_WAVES) {
        return false;
    }
    if (delay_seconds < 0.0f || interval_seconds < 0.0f) return false;
    if (unit_count == 0u || unit_kind == 0u) {
        return false;
    }

    wave = &schedule->waves[schedule->wave_count];
    wave->delay_seconds = delay_seconds;
    wave->interval_seconds = interval_seconds;
    wave->unit_count = unit_count;
    wave->unit_kind = unit_kind;
    ++schedule->wave_count;
    schedule->complete = false;
    return true;
}

void zcsr_tower_defense_wave_schedule_reset(
    zcsr_tower_defense_wave_schedule* schedule) {
    if (!schedule) return;
    schedule->current_wave_index = 0u;
    schedule->spawned_in_current_wave = 0u;
    schedule->complete = schedule->wave_count == 0u;
    schedule->running = schedule->wave_count > 0u;
    schedule->time_until_next_spawn_seconds =
        schedule->running ? schedule->waves[0].delay_seconds : 0.0f;
}

bool zcsr_tower_defense_wave_schedule_step_seconds(
    zcsr_tower_defense_wave_schedule* schedule,
    float delta_seconds,
    zcsr_tower_defense_spawn* out_spawn) {
    if (!schedule || !out_spawn) return false;
    if (!schedule->running || schedule->complete) return false;
    if (delta_seconds < 0.0f) return false;

    schedule->time_until_next_spawn_seconds -= delta_seconds;

    while (schedule->time_until_next_spawn_seconds <= 0.0f) {
        zcsr_tower_defense_wave* wave =
            &schedule->waves[schedule->current_wave_index];

        if (schedule->spawned_in_current_wave < wave->unit_count) {
            out_spawn->wave_index = schedule->current_wave_index;
            out_spawn->unit_kind = wave->unit_kind;
            out_spawn->spawned_index = schedule->spawned_in_current_wave;
            ++schedule->spawned_in_current_wave;
            schedule->time_until_next_spawn_seconds += wave->interval_seconds;

            if (schedule->current_wave_index + 1u >= schedule->wave_count &&
                schedule->spawned_in_current_wave >= wave->unit_count) {
                schedule->complete = true;
                schedule->running = false;
            }
            return true;
        }

        if (schedule->current_wave_index + 1u >= schedule->wave_count) {
            schedule->complete = true;
            schedule->running = false;
            return false;
        }

        ++schedule->current_wave_index;
        schedule->spawned_in_current_wave = 0u;
        schedule->time_until_next_spawn_seconds +=
            schedule->waves[schedule->current_wave_index].delay_seconds;
    }

    return false;
}

bool zcsr_tower_defense_wave_schedule_is_complete(
    const zcsr_tower_defense_wave_schedule* schedule) {
    return schedule ? schedule->complete : true;
}

/* ---- Placement --------------------------------------------------------- */
static zcsr_tower_defense_place_result td_placement_check(
    const zcsr_game_two_dimensional_grid* grid, const uint8_t* blocked,
    uint32_t blocked_stride, float x, float y, uint32_t cost, uint32_t gold,
    zcsr_game_two_dimensional_cell* out_cell) {
    zcsr_game_two_dimensional_cell cell;
    if (!grid || grid->cell_width <= 0.0f || grid->cell_height <= 0.0f) {
        return ZCSR_TD_PLACE_INVALID;
    }
    if (!zcsr_game_two_dimensional_grid_world_to_cell(grid, x, y, &cell)) {
        return ZCSR_TD_PLACE_INVALID;
    }
    if (blocked) {
        uint32_t stride = blocked_stride ? blocked_stride : grid->columns;
        if (blocked[cell.row * stride + cell.column] != 0u) return ZCSR_TD_PLACE_BLOCKED;
    }
    if (grid->occupied_kind != NULL &&
        zcsr_game_two_dimensional_grid_occupied_kind_at(grid, cell.row, cell.column) !=
            grid->empty_kind) {
        return ZCSR_TD_PLACE_OCCUPIED;
    }
    if (gold < cost) return ZCSR_TD_PLACE_COST;
    if (out_cell) *out_cell = cell;
    return ZCSR_TD_PLACE_OK;
}

zcsr_tower_defense_place_result zcsr_tower_defense_placement_legal(
    const zcsr_game_two_dimensional_grid* grid, const uint8_t* blocked,
    uint32_t blocked_stride, float x, float y, uint32_t cost, uint32_t gold) {
    return td_placement_check(grid, blocked, blocked_stride, x, y, cost, gold, NULL);
}

zcsr_tower_defense_place_result zcsr_tower_defense_placement_commit(
    zcsr_game_two_dimensional_grid* grid, const uint8_t* blocked,
    uint32_t blocked_stride, float x, float y, uint32_t tower_kind, uint32_t cost,
    uint32_t* gold) {
    zcsr_game_two_dimensional_cell cell;
    zcsr_tower_defense_place_result rc;
    if (!gold || tower_kind == 0u) return ZCSR_TD_PLACE_INVALID;
    rc = td_placement_check(grid, blocked, blocked_stride, x, y, cost, *gold, &cell);
    if (rc != ZCSR_TD_PLACE_OK) return rc;
    if (!zcsr_game_two_dimensional_grid_try_occupy(grid, cell.row, cell.column, tower_kind)) {
        return ZCSR_TD_PLACE_OCCUPIED;
    }
    *gold -= cost;
    return ZCSR_TD_PLACE_OK;
}

/* ---- Target policy ----------------------------------------------------- */
bool zcsr_tower_defense_select_target(
    zcsr_tower_defense_target_policy policy,
    const zcsr_tower_defense_target_candidate* candidates, uint32_t count,
    uint32_t* out_index) {
    uint32_t i;
    uint32_t best = 0u;
    if (!candidates || count == 0u || !out_index) return false;
    for (i = 1u; i < count; i++) {
        const zcsr_tower_defense_target_candidate* a = &candidates[i];
        const zcsr_tower_defense_target_candidate* b = &candidates[best];
        bool better = false;
        switch (policy) {
            case ZCSR_TD_TARGET_FIRST: better = a->path_progress > b->path_progress; break;
            case ZCSR_TD_TARGET_LAST: better = a->path_progress < b->path_progress; break;
            case ZCSR_TD_TARGET_NEAREST: better = a->distance < b->distance; break;
            case ZCSR_TD_TARGET_STRONGEST: better = a->hp > b->hp; break;
            case ZCSR_TD_TARGET_WEAKEST: better = a->hp < b->hp; break;
            default: return false;
        }
        if (better) best = i;
    }
    *out_index = best;
    return true;
}

/* ---- Path progress / arrival ------------------------------------------ */
bool zcsr_tower_defense_path_evaluate(
    const float* waypoints_xy, uint32_t waypoint_count, float travelled_distance,
    zcsr_tower_defense_path_progress* out_progress) {
    float total = 0.0f;
    float remaining;
    uint32_t i;
    if (!waypoints_xy || !out_progress || waypoint_count < 2u) return false;
    for (i = 0u; i + 1u < waypoint_count; i++) {
        float dx = waypoints_xy[2u * (i + 1u)] - waypoints_xy[2u * i];
        float dy = waypoints_xy[2u * (i + 1u) + 1u] - waypoints_xy[2u * i + 1u];
        float len = sqrtf(dx * dx + dy * dy);
        if (!(len >= 0.0f) || !isfinite(len)) return false;
        total += len;
    }
    if (!(total > 0.0f)) return false;
    if (!(travelled_distance >= 0.0f)) travelled_distance = 0.0f;
    if (travelled_distance > total) travelled_distance = total;
    remaining = travelled_distance;
    for (i = 0u; i + 1u < waypoint_count; i++) {
        float x0 = waypoints_xy[2u * i];
        float y0 = waypoints_xy[2u * i + 1u];
        float x1 = waypoints_xy[2u * (i + 1u)];
        float y1 = waypoints_xy[2u * (i + 1u) + 1u];
        float dx = x1 - x0, dy = y1 - y0;
        float len = sqrtf(dx * dx + dy * dy);
        if (remaining <= len || i + 2u == waypoint_count) {
            float t = len > 0.0f ? remaining / len : 1.0f;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            out_progress->segment_index = i;
            out_progress->segment_t = t;
            out_progress->x = x0 + dx * t;
            out_progress->y = y0 + dy * t;
            out_progress->total_progress = travelled_distance / total;
            out_progress->arrived = travelled_distance >= total;
            return true;
        }
        remaining -= len;
    }
    return false;
}

/* ---- Upgrade / sell ---------------------------------------------------- */
bool zcsr_tower_defense_tower_upgrade(zcsr_tower_defense_tower* tower, uint32_t* gold) {
    if (!tower || !gold) return false;
    if (tower->level == 0u || tower->next_upgrade_cost == 0u) return false;
    if (*gold < tower->next_upgrade_cost) return false;
    *gold -= tower->next_upgrade_cost;
    tower->total_spent += tower->next_upgrade_cost;
    tower->level++;
    return true;
}

uint32_t zcsr_tower_defense_tower_sell_refund(const zcsr_tower_defense_tower* tower) {
    if (!tower || tower->level == 0u || tower->refund_rate_pct == 0u) return 0u;
    {
        uint32_t pct = tower->refund_rate_pct > 100u ? 100u : tower->refund_rate_pct;
        return (uint32_t)(((uint64_t)tower->total_spent * (uint64_t)pct) / 100u);
    }
}

bool zcsr_tower_defense_tower_sell(zcsr_tower_defense_tower* tower, uint32_t* gold,
                                   uint32_t* out_refund) {
    uint32_t refund;
    if (!tower || !gold || tower->level == 0u) return false;
    refund = zcsr_tower_defense_tower_sell_refund(tower);
    *gold += refund;
    if (out_refund) *out_refund = refund;
    tower->level = 0u;
    return true;
}
