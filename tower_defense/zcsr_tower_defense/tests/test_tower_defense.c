#include "zcsr_tower_defense.h"

#include <math.h>
#include <stdio.h>

static int expect(int condition, const char* label) {
    if (!condition) printf("FAIL: %s\n", label);
    return condition ? 0 : 1;
}

int main(void) {
    zcsr_tower_defense_wave_schedule schedule;
    zcsr_tower_defense_spawn spawn;
    int fails = 0;

    fails += expect(zcsr_tower_defense_lane_clamp(5u, -1) == 0,
                    "lane clamp low");
    fails += expect(zcsr_tower_defense_lane_clamp(5u, 2) == 2,
                    "lane clamp inside");
    fails += expect(zcsr_tower_defense_lane_clamp(5u, 8) == 4,
                    "lane clamp high");
    fails += expect(zcsr_tower_defense_lane_clamp(0u, 8) == 0,
                    "lane clamp zero lanes");

    zcsr_tower_defense_wave_schedule_initialize(&schedule);
    fails += expect(zcsr_tower_defense_wave_schedule_is_complete(&schedule),
                    "empty schedule complete");
    fails += expect(zcsr_tower_defense_wave_schedule_add_wave(
                        &schedule, 0.5f, 1.0f, 2u, 1u),
                    "add wave one");
    fails += expect(zcsr_tower_defense_wave_schedule_add_wave(
                        &schedule, 2.0f, 0.5f, 1u, 2u),
                    "add wave two");
    fails += expect(!zcsr_tower_defense_wave_schedule_add_wave(
                        &schedule, 0.0f, 0.0f, 0u, 3u),
                    "zero count rejected");
    fails += expect(!zcsr_tower_defense_wave_schedule_add_wave(
                        &schedule, -1.0f, 0.0f, 1u, 3u),
                    "negative delay rejected");

    zcsr_tower_defense_wave_schedule_reset(&schedule);
    fails += expect(!zcsr_tower_defense_wave_schedule_is_complete(&schedule),
                    "reset not complete");
    fails += expect(zcsr_tower_defense_wave_schedule_step_seconds(
                        &schedule, 0.5f, &spawn),
                    "first spawn at delay boundary");
    fails += expect(spawn.wave_index == 0u && spawn.unit_kind == 1u &&
                        spawn.spawned_index == 0u,
                    "first spawn payload");
    fails += expect(zcsr_tower_defense_wave_schedule_step_seconds(
                        &schedule, 1.0f, &spawn),
                    "second spawn");
    fails += expect(spawn.spawned_index == 1u, "second spawn index");
    fails += expect(!zcsr_tower_defense_wave_schedule_is_complete(&schedule),
                    "second spawn not complete");
    fails += expect(zcsr_tower_defense_wave_schedule_step_seconds(
                        &schedule, 3.0f, &spawn),
                    "second wave first spawn");
    fails += expect(spawn.wave_index == 1u && spawn.unit_kind == 2u &&
                        spawn.spawned_index == 0u,
                    "second wave payload");
    fails += expect(zcsr_tower_defense_wave_schedule_is_complete(&schedule),
                    "schedule complete after last spawn");
    fails += expect(!zcsr_tower_defense_wave_schedule_step_seconds(
                        &schedule, 0.0f, &spawn),
                    "no spawn after complete");

    /* ---- placement / target policy / path / upgrade-sell ---- */
    {
        zcsr_game_two_dimensional_grid grid;
        uint32_t occupancy[12];
        uint8_t blocked[12];
        uint32_t gold = 10u;
        int i;
        for (i = 0; i < 12; i++) blocked[i] = 0u;
        blocked[5] = 1u; /* row 1, col 1 not buildable */
        zcsr_game_two_dimensional_grid_initialize(&grid, 3u, 4u, 0.0f, 0.0f, 10.0f, 10.0f);
        fails += expect(zcsr_game_two_dimensional_grid_bind_occupancy(&grid, occupancy, 4u, 0u),
                        "bind occupancy");
        fails += expect(zcsr_tower_defense_placement_legal(&grid, blocked, 4u, 5.0f, 5.0f, 4u, gold) ==
                            ZCSR_TD_PLACE_OK,
                        "legal placement");
        fails += expect(zcsr_tower_defense_placement_legal(&grid, blocked, 4u, 15.0f, 15.0f, 4u, gold) ==
                            ZCSR_TD_PLACE_BLOCKED,
                        "blocked cell rejected");
        fails += expect(zcsr_tower_defense_placement_legal(&grid, blocked, 4u, 5.0f, 5.0f, 40u, gold) ==
                            ZCSR_TD_PLACE_COST,
                        "insufficient gold rejected");
        fails += expect(zcsr_tower_defense_placement_legal(&grid, blocked, 4u, -1.0f, 5.0f, 4u, gold) ==
                            ZCSR_TD_PLACE_INVALID,
                        "outside board rejected");
        fails += expect(zcsr_tower_defense_placement_commit(&grid, blocked, 4u, 5.0f, 5.0f, 7u, 4u, &gold) ==
                            ZCSR_TD_PLACE_OK && gold == 6u &&
                            zcsr_game_two_dimensional_grid_occupied_kind_at(&grid, 0u, 0u) == 7u,
                        "commit placement deducts gold and occupies");
        fails += expect(zcsr_tower_defense_placement_commit(&grid, blocked, 4u, 5.0f, 5.0f, 7u, 4u, &gold) ==
                            ZCSR_TD_PLACE_OCCUPIED && gold == 6u,
                        "occupied cell rejected without charge");
    }
    {
        zcsr_tower_defense_target_candidate c[3];
        uint32_t idx = 99u;
        c[0].id = 1u; c[0].path_progress = 0.8f; c[0].hp = 50.0f; c[0].distance = 5.0f;
        c[1].id = 2u; c[1].path_progress = 0.4f; c[1].hp = 120.0f; c[1].distance = 2.0f;
        c[2].id = 3u; c[2].path_progress = 0.4f; c[2].hp = 120.0f; c[2].distance = 2.0f;
        fails += expect(zcsr_tower_defense_select_target(ZCSR_TD_TARGET_FIRST, c, 3u, &idx) &&
                            idx == 0u, "target first");
        fails += expect(zcsr_tower_defense_select_target(ZCSR_TD_TARGET_LAST, c, 3u, &idx) &&
                            idx == 1u, "target last tie keeps lower index");
        fails += expect(zcsr_tower_defense_select_target(ZCSR_TD_TARGET_NEAREST, c, 3u, &idx) &&
                            idx == 1u, "target nearest");
        fails += expect(zcsr_tower_defense_select_target(ZCSR_TD_TARGET_STRONGEST, c, 3u, &idx) &&
                            idx == 1u, "target strongest");
        fails += expect(zcsr_tower_defense_select_target(ZCSR_TD_TARGET_WEAKEST, c, 3u, &idx) &&
                            idx == 0u, "target weakest");
        fails += expect(!zcsr_tower_defense_select_target(ZCSR_TD_TARGET_FIRST, c, 0u, &idx),
                        "empty candidate list");
    }
    {
        float waypoints[6] = { 0.0f, 0.0f, 3.0f, 0.0f, 3.0f, 4.0f };
        zcsr_tower_defense_path_progress p;
        fails += expect(zcsr_tower_defense_path_evaluate(waypoints, 3u, 1.5f, &p) &&
                            !p.arrived && fabsf(p.x - 1.5f) < 1e-4f && fabsf(p.y) < 1e-4f &&
                            fabsf(p.total_progress - 1.5f / 7.0f) < 1e-4f,
                        "path mid first segment");
        fails += expect(zcsr_tower_defense_path_evaluate(waypoints, 3u, 5.5f, &p) &&
                            fabsf(p.x - 3.0f) < 1e-4f && fabsf(p.y - 2.5f) < 1e-4f &&
                            p.segment_index == 1u,
                        "path second segment");
        fails += expect(zcsr_tower_defense_path_evaluate(waypoints, 3u, 100.0f, &p) &&
                            p.arrived && fabsf(p.x - 3.0f) < 1e-4f && fabsf(p.y - 4.0f) < 1e-4f &&
                            fabsf(p.total_progress - 1.0f) < 1e-4f,
                        "path arrival clamped");
        fails += expect(!zcsr_tower_defense_path_evaluate(waypoints, 1u, 0.0f, &p),
                        "path needs two waypoints");
    }
    {
        zcsr_tower_defense_tower tower;
        uint32_t gold = 100u;
        uint32_t refund = 0u;
        tower.kind = 1u;
        tower.level = 1u;
        tower.total_spent = 30u;
        tower.next_upgrade_cost = 20u;
        tower.refund_rate_pct = 50u;
        fails += expect(zcsr_tower_defense_tower_upgrade(&tower, &gold) && gold == 80u &&
                            tower.level == 2u && tower.total_spent == 50u,
                        "upgrade deducts cost");
        gold = 5u;
        fails += expect(!zcsr_tower_defense_tower_upgrade(&tower, &gold) && gold == 5u &&
                            tower.level == 2u,
                        "upgrade insufficient gold unchanged");
        gold = 0u;
        fails += expect(zcsr_tower_defense_tower_sell(&tower, &gold, &refund) && gold == 25u &&
                            refund == 25u && tower.level == 0u,
                        "sell refunds half of total spent");
        fails += expect(!zcsr_tower_defense_tower_sell(&tower, &gold, &refund) && gold == 25u,
                        "double sell rejected");
    }

    if (fails == 0) printf("test_tower_defense: PASS\n");
    return fails ? 1 : 0;
}
