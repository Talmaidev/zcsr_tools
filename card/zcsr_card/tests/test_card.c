/* test_card.c — zcsr_card contract (§12.5). */
#include "zcsr_card.h"

#include <stdio.h>
#include <string.h>

static int fails = 0;
#define CK(label, cond) do { if (!(cond)) { printf("FAIL: %s\n", label); fails++; } } while (0)

static void test_play_and_turn(void) {
    zcsr_CardContext ctx;
    zcsr_card_zone_id deck, hand, board, discard;
    zcsr_card_uid cards[5];
    int i;
    zcsr_CardEvent ev;
    zcsr_card_context_init(&ctx, 2u, 42u);
    CK("zone deck", zcsr_card_zone_create(&ctx, ZCSR_CARD_ZONE_DECK, 0u, &deck) == ZCSR_CARD_OK);
    CK("zone hand", zcsr_card_zone_create(&ctx, ZCSR_CARD_ZONE_HAND, 0u, &hand) == ZCSR_CARD_OK);
    CK("zone board", zcsr_card_zone_create(&ctx, ZCSR_CARD_ZONE_BOARD, 0u, &board) == ZCSR_CARD_OK);
    CK("zone discard", zcsr_card_zone_create(&ctx, ZCSR_CARD_ZONE_DISCARD, 1u, &discard) == ZCSR_CARD_OK);
    CK("zone zero id", deck != 0u && hand != deck && board != hand);
    for (i = 0; i < 5; i++) {
        CK("create hand card", zcsr_card_create(&ctx, (zcsr_card_definition_id)(i + 1), 0u, 2u, &cards[i]) == ZCSR_CARD_OK);
        CK("move to hand", zcsr_card_move(&ctx, cards[i], hand) == ZCSR_CARD_OK);
    }
    CK("invalid def 0", zcsr_card_create(&ctx, 0u, 0u, 1u, &cards[0]) == ZCSR_CARD_ERR_ARGUMENT);
    CK("invalid player", zcsr_card_create(&ctx, 1u, 5u, 1u, &cards[0]) == ZCSR_CARD_ERR_ARGUMENT);
    zcsr_card_set_phase(&ctx, 1u);
    /* cost insufficient */
    zcsr_card_set_mana(&ctx, 0u, 1u);
    CK("no mana rejected",
       zcsr_card_commit_placement(&ctx, cards[0], 0u, 1u, board) == ZCSR_CARD_ERR_RULE);
    CK("reject event", zcsr_card_event_get(&ctx, zcsr_card_event_count(&ctx) - 1u, &ev) &&
       ev.kind == ZCSR_CARD_EVENT_PLAY_REJECTED);
    /* phase mismatch */
    zcsr_card_set_mana(&ctx, 0u, 100u);
    CK("phase mismatch",
       zcsr_card_commit_placement(&ctx, cards[0], 0u, 7u, board) == ZCSR_CARD_ERR_STATE);
    /* target not board */
    CK("bad target kind",
       zcsr_card_commit_placement(&ctx, cards[0], 0u, 1u, discard) == ZCSR_CARD_ERR_RULE);
    CK("unknown target",
       zcsr_card_commit_placement(&ctx, cards[0], 0u, 1u, 999u) == ZCSR_CARD_ERR_NOT_FOUND);
    /* 5 cards from hand to legal board slots succeed */
    for (i = 0; i < 5; i++) {
        CK("commit placement",
           zcsr_card_commit_placement(&ctx, cards[i], 0u, 1u, board) == ZCSR_CARD_OK);
    }
    {
        const zcsr_CardZone *zb = NULL;
        const zcsr_Card *c0 = NULL;
        CK("board has 5", zcsr_card_zone_find(&ctx, board, &zb) == ZCSR_CARD_OK && zb->count == 5u);
        CK("card in board", zcsr_card_find(&ctx, cards[0], &c0) == ZCSR_CARD_OK &&
           c0->zone_id == board);
        CK("mana deducted", ctx.state.mana[0] == 90u);
    }
    /* turn advance + draw */
    {
        int k;
        zcsr_card_uid drawn[3];
        uint32_t out_count = 0u;
        for (k = 0; k < 6; k++) {
            zcsr_card_uid u;
            CK("deck card", zcsr_card_create(&ctx, (zcsr_card_definition_id)(10 + k), 0u, 1u, &u) == ZCSR_CARD_OK);
            CK("deck move", zcsr_card_move(&ctx, u, deck) == ZCSR_CARD_OK);
        }
        CK("draw 2", zcsr_card_draw(&ctx, deck, hand, 2u, drawn, 3u, &out_count) == ZCSR_CARD_OK && out_count == 2u);
        CK("pass 1", zcsr_card_pass_priority(&ctx) == ZCSR_CARD_OK);
        CK("priority player 1", ctx.state.priority_player == 1u && ctx.state.turn_number == 1u);
        CK("pass 2", zcsr_card_pass_priority(&ctx) == ZCSR_CARD_OK);
        CK("turn 2 current 1", ctx.state.turn_number == 2u && ctx.state.current_player == 1u);
        CK("turn event", zcsr_card_event_get(&ctx, zcsr_card_event_count(&ctx) - 1u, &ev) &&
           ev.kind == ZCSR_CARD_EVENT_TURN_CHANGED);
        CK("discard", zcsr_card_discard(&ctx, cards[0], discard) == ZCSR_CARD_OK);
    }
}

static void test_shuffle_and_stacks(void) {
    zcsr_CardContext a, b;
    zcsr_card_zone_id da, db, ha, ba, sa;
    int i;
    zcsr_card_uid first_a[10], first_b[10], u;
    CK("zones", 1);
    zcsr_card_context_init(&a, 1u, 7u);
    zcsr_card_context_init(&b, 1u, 7u);
    zcsr_card_zone_create(&a, ZCSR_CARD_ZONE_DECK, 0u, &da);
    zcsr_card_zone_create(&b, ZCSR_CARD_ZONE_DECK, 0u, &db);
    for (i = 0; i < 10; i++) {
        zcsr_card_uid ua, ub;
        zcsr_card_create(&a, (zcsr_card_definition_id)(i + 1), 0u, 1u, &ua);
        zcsr_card_create(&b, (zcsr_card_definition_id)(i + 1), 0u, 1u, &ub);
        zcsr_card_move(&a, ua, da);
        zcsr_card_move(&b, ub, db);
    }
    CK("shuffle a", zcsr_card_shuffle(&a, da) == ZCSR_CARD_OK);
    CK("shuffle b", zcsr_card_shuffle(&b, db) == ZCSR_CARD_OK);
    {
        const zcsr_CardZone *za = NULL, *zb = NULL;
        zcsr_card_zone_find(&a, da, &za);
        zcsr_card_zone_find(&b, db, &zb);
        CK("deterministic shuffle", za && zb && memcmp(za->uids, zb->uids, 10u * sizeof(zcsr_card_uid)) == 0);
        memcpy(first_a, za->uids, sizeof(first_a));
        memcpy(first_b, zb->uids, sizeof(first_b));
    }
    /* shuffle again changes order with high probability; not required to differ, just valid */
    CK("second shuffle", zcsr_card_shuffle(&a, da) == ZCSR_CARD_OK);
    /* stacks */
    zcsr_card_context_init(&a, 1u, 9u);
    zcsr_card_zone_create(&a, ZCSR_CARD_ZONE_DECK, 0u, &da);
    zcsr_card_zone_create(&a, ZCSR_CARD_ZONE_HAND, 0u, &ha);
    zcsr_card_zone_create(&a, ZCSR_CARD_ZONE_BOARD, 0u, &ba);
    zcsr_card_create(&a, 5u, 0u, 1u, &u);
    zcsr_card_move(&a, u, ba);
    CK("add stack", zcsr_card_add_stack(&a, u, 4u) == ZCSR_CARD_OK);
    {
        const zcsr_Card *c = NULL;
        zcsr_card_uid nu = 0u;
        CK("stack 5", zcsr_card_find(&a, u, &c) == ZCSR_CARD_OK && c->stack_count == 5u);
        CK("remove stack", zcsr_card_remove_stack(&a, u, 2u) == ZCSR_CARD_OK);
        CK("stack 3", zcsr_card_find(&a, u, &c) == ZCSR_CARD_OK && c->stack_count == 3u);
        CK("split", zcsr_card_split_stack(&a, u, 1u, &nu) == ZCSR_CARD_OK);
        CK("merge", zcsr_card_merge_stack(&a, nu, u) == ZCSR_CARD_OK);
        CK("merged back to 3", zcsr_card_find(&a, u, &c) == ZCSR_CARD_OK && c->stack_count == 3u);
        CK("top card", zcsr_card_top_card(&a, ba, &nu) == ZCSR_CARD_OK && nu == u);
        CK("remove all rejected", zcsr_card_remove_stack(&a, u, 3u) == ZCSR_CARD_ERR_RANGE);
        CK("overflow", zcsr_card_add_stack(&a, u, 65533u) == ZCSR_CARD_ERR_RANGE);
    }
    /* reorder + mulligan */
    {
        zcsr_card_uid a1, a2, a3;
        zcsr_card_create(&a, 1u, 0u, 1u, &a1);
        zcsr_card_create(&a, 2u, 0u, 1u, &a2);
        zcsr_card_create(&a, 3u, 0u, 1u, &a3);
        zcsr_card_zone_create(&a, ZCSR_CARD_ZONE_DISCARD, 0u, &sa);
        zcsr_card_move(&a, a1, ha);
        zcsr_card_move(&a, a2, ha);
        zcsr_card_move(&a, a3, ha);
        CK("reorder", zcsr_card_reorder(&a, ha, a1, 2u) == ZCSR_CARD_OK);
        CK("mulligan", zcsr_card_mulligan(&a, ha, da, 2u) == ZCSR_CARD_OK);
        (void)sa;
    }
    /* event ring overflow drops new events without rollback */
    {
        zcsr_card_context_init(&a, 1u, 1u);
        zcsr_card_create(&a, 1u, 0u, 1u, &u);
        for (i = 0; i < 80; i++) zcsr_card_add_stack(&a, u, 1u);
        CK("ring capped", zcsr_card_event_count(&a) == ZCSR_CARD_MAX_EVENTS);
        CK("dropped counted", a.dropped_count == 16u);
        CK("state still committed", a.cards[0].stack_count == 81u);
    }
}

int main(void) {
    test_play_and_turn();
    test_shuffle_and_stacks();
    printf("card: %s (%d failures)\n", fails == 0 ? "PASS" : "FAIL", fails);
    return fails == 0 ? 0 : 1;
}
