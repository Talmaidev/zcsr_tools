/* zcsr_tools / card / zcsr_card — card domain pack implementation. */
#include "zcsr_card.h"

#include <string.h>

static void card_event_push(zcsr_CardContext *ctx, zcsr_CardEventKind kind, zcsr_card_uid uid,
                            zcsr_card_zone_id from_zone, zcsr_card_zone_id to_zone,
                            uint32_t player, uint32_t amount) {
    zcsr_CardEvent ev;
    ev.kind = kind;
    ev.uid = uid;
    ev.from_zone = from_zone;
    ev.to_zone = to_zone;
    ev.player = player;
    ev.amount = amount;
    if (ctx->event_count >= ZCSR_CARD_MAX_EVENTS) {
        ctx->dropped_count++;
        return;
    }
    ctx->events[ctx->event_next] = ev;
    ctx->event_next = (ctx->event_next + 1u) % ZCSR_CARD_MAX_EVENTS;
    ctx->event_count++;
}

static zcsr_Card *card_mut(zcsr_CardContext *ctx, zcsr_card_uid uid) {
    uint32_t i;
    if (uid == 0u) return NULL;
    for (i = 0u; i < ZCSR_CARD_MAX_CARDS; i++) {
        if (ctx->cards[i].alive && ctx->cards[i].uid == uid) return &ctx->cards[i];
    }
    return NULL;
}

static zcsr_CardZone *zone_mut(zcsr_CardContext *ctx, zcsr_card_zone_id zone_id) {
    uint32_t i;
    if (zone_id == 0u) return NULL;
    for (i = 0u; i < ctx->zone_count; i++) {
        if (ctx->zones[i].id == zone_id) return &ctx->zones[i];
    }
    return NULL;
}

static bool zone_remove_uid(zcsr_CardZone *z, zcsr_card_uid uid, uint32_t *out_index) {
    uint32_t i;
    for (i = 0u; i < z->count; i++) {
        if (z->uids[i] == uid) {
            uint32_t j;
            if (out_index) *out_index = i;
            for (j = i; j + 1u < z->count; j++) z->uids[j] = z->uids[j + 1u];
            z->count--;
            return true;
        }
    }
    return false;
}

static zcsr_CardResult zone_push_uid(zcsr_CardZone *z, zcsr_card_uid uid) {
    if (z->count >= ZCSR_CARD_MAX_CARDS_PER_ZONE) return ZCSR_CARD_ERR_FULL;
    z->uids[z->count++] = uid;
    return ZCSR_CARD_OK;
}

void zcsr_card_context_init(zcsr_CardContext *ctx, uint32_t player_count, uint32_t rng_seed) {
    if (!ctx) return;
    memset(ctx, 0, sizeof(*ctx));
    if (player_count == 0u) player_count = 1u;
    if (player_count > ZCSR_CARD_MAX_PLAYERS) player_count = ZCSR_CARD_MAX_PLAYERS;
    ctx->next_uid = 1u;
    ctx->next_zone_id = 1u;
    ctx->state.player_count = player_count;
    ctx->state.turn_number = 1u;
    zcsr_rng_seed(&ctx->rng, rng_seed);
}

zcsr_CardResult zcsr_card_zone_create(zcsr_CardContext *ctx, zcsr_CardZoneKind kind,
                                      uint32_t owner, zcsr_card_zone_id *out_zone_id) {
    zcsr_CardZone *z;
    if (!ctx || !out_zone_id) return ZCSR_CARD_ERR_ARGUMENT;
    if (kind < ZCSR_CARD_ZONE_DECK || kind > ZCSR_CARD_ZONE_BOARD) return ZCSR_CARD_ERR_ARGUMENT;
    if (ctx->state.player_count > 0u && owner >= ctx->state.player_count)
        return ZCSR_CARD_ERR_ARGUMENT;
    if (ctx->zone_count >= ZCSR_CARD_MAX_ZONES) return ZCSR_CARD_ERR_FULL;
    z = &ctx->zones[ctx->zone_count++];
    memset(z, 0, sizeof(*z));
    z->id = ctx->next_zone_id++;
    z->kind = kind;
    z->owner = owner;
    *out_zone_id = z->id;
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_create(zcsr_CardContext *ctx, zcsr_card_definition_id definition_id,
                                 uint32_t owner, uint32_t cost, zcsr_card_uid *out_uid) {
    uint32_t i;
    zcsr_Card *c = NULL;
    if (!ctx || !out_uid || definition_id == 0u) return ZCSR_CARD_ERR_ARGUMENT;
    if (ctx->state.player_count > 0u && owner >= ctx->state.player_count)
        return ZCSR_CARD_ERR_ARGUMENT;
    for (i = 0u; i < ZCSR_CARD_MAX_CARDS; i++) {
        if (!ctx->cards[i].alive) { c = &ctx->cards[i]; break; }
    }
    if (!c) return ZCSR_CARD_ERR_FULL;
    memset(c, 0, sizeof(*c));
    c->alive = true;
    c->uid = ctx->next_uid++;
    c->definition_id = definition_id;
    c->owner = owner;
    c->cost = cost;
    c->stack_count = 1u;
    c->zone_id = 0u;
    ctx->card_count++;
    *out_uid = c->uid;
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_find(const zcsr_CardContext *ctx, zcsr_card_uid uid,
                               const zcsr_Card **out_card) {
    uint32_t i;
    if (!ctx || !out_card) return ZCSR_CARD_ERR_ARGUMENT;
    if (uid == 0u) return ZCSR_CARD_ERR_ARGUMENT;
    for (i = 0u; i < ZCSR_CARD_MAX_CARDS; i++) {
        if (ctx->cards[i].alive && ctx->cards[i].uid == uid) {
            *out_card = &ctx->cards[i];
            return ZCSR_CARD_OK;
        }
    }
    return ZCSR_CARD_ERR_NOT_FOUND;
}

zcsr_CardResult zcsr_card_zone_find(const zcsr_CardContext *ctx, zcsr_card_zone_id zone_id,
                                    const zcsr_CardZone **out_zone) {
    uint32_t i;
    if (!ctx || !out_zone) return ZCSR_CARD_ERR_ARGUMENT;
    if (zone_id == 0u) return ZCSR_CARD_ERR_NOT_FOUND;
    for (i = 0u; i < ctx->zone_count; i++) {
        if (ctx->zones[i].id == zone_id) {
            *out_zone = &ctx->zones[i];
            return ZCSR_CARD_OK;
        }
    }
    return ZCSR_CARD_ERR_NOT_FOUND;
}

zcsr_CardResult zcsr_card_move(zcsr_CardContext *ctx, zcsr_card_uid uid, zcsr_card_zone_id to_zone) {
    zcsr_Card *c;
    zcsr_CardZone *dst;
    zcsr_CardZone *src = NULL;
    zcsr_card_zone_id from_zone;
    zcsr_CardResult rc;
    if (!ctx) return ZCSR_CARD_ERR_ARGUMENT;
    if (uid == 0u || to_zone == 0u) return ZCSR_CARD_ERR_ARGUMENT;
    c = card_mut(ctx, uid);
    if (!c) return ZCSR_CARD_ERR_NOT_FOUND;
    dst = zone_mut(ctx, to_zone);
    if (!dst) return ZCSR_CARD_ERR_NOT_FOUND;
    if (c->zone_id == to_zone) return ZCSR_CARD_OK;
    if (dst->count >= ZCSR_CARD_MAX_CARDS_PER_ZONE) return ZCSR_CARD_ERR_FULL;
    from_zone = c->zone_id;
    if (from_zone != 0u) {
        src = zone_mut(ctx, from_zone);
        if (src && !zone_remove_uid(src, uid, NULL)) return ZCSR_CARD_ERR_STATE;
    }
    rc = zone_push_uid(dst, uid);
    if (rc != ZCSR_CARD_OK) {
        if (src) {
            uint32_t dummy;
            /* rollback: put back into source zone */
            (void)dummy;
            if (src->count < ZCSR_CARD_MAX_CARDS_PER_ZONE) src->uids[src->count++] = uid;
        }
        return rc;
    }
    c->zone_id = to_zone;
    card_event_push(ctx, ZCSR_CARD_EVENT_MOVED, uid, from_zone, to_zone, dst->owner, 0u);
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_discard(zcsr_CardContext *ctx, zcsr_card_uid uid,
                                  zcsr_card_zone_id discard_zone) {
    zcsr_CardResult rc;
    if (!ctx) return ZCSR_CARD_ERR_ARGUMENT;
    rc = zcsr_card_move(ctx, uid, discard_zone);
    if (rc != ZCSR_CARD_OK) return rc;
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_reorder(zcsr_CardContext *ctx, zcsr_card_zone_id zone_id,
                                  zcsr_card_uid uid, uint32_t new_index) {
    zcsr_CardZone *z;
    uint32_t old_index = 0u;
    uint32_t i;
    if (!ctx) return ZCSR_CARD_ERR_ARGUMENT;
    z = zone_mut(ctx, zone_id);
    if (!z) return ZCSR_CARD_ERR_NOT_FOUND;
    if (!zone_remove_uid(z, uid, &old_index)) return ZCSR_CARD_ERR_NOT_FOUND;
    if (new_index >= z->count) new_index = z->count;
    for (i = z->count; i > new_index; i--) z->uids[i] = z->uids[i - 1u];
    z->uids[new_index] = uid;
    z->count++;
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_draw(zcsr_CardContext *ctx, zcsr_card_zone_id from_zone,
                               zcsr_card_zone_id to_zone, uint32_t count,
                               zcsr_card_uid *out_uids, uint32_t out_cap, uint32_t *out_count) {
    zcsr_CardZone *src;
    zcsr_CardZone *dst;
    uint32_t drawn = 0u;
    uint32_t i;
    if (!ctx || (count > 0u && !out_uids)) return ZCSR_CARD_ERR_ARGUMENT;
    src = zone_mut(ctx, from_zone);
    if (!src) return ZCSR_CARD_ERR_NOT_FOUND;
    dst = zone_mut(ctx, to_zone);
    if (!dst) return ZCSR_CARD_ERR_NOT_FOUND;
    if (from_zone == to_zone) return ZCSR_CARD_ERR_ARGUMENT;
    for (i = 0u; i < count; i++) {
        zcsr_card_uid uid;
        zcsr_Card *c;
        if (src->count == 0u || dst->count >= ZCSR_CARD_MAX_CARDS_PER_ZONE) break;
        uid = src->uids[src->count - 1u];
        src->count--;
        c = card_mut(ctx, uid);
        if (!c) continue;
        dst->uids[dst->count++] = uid;
        c->zone_id = to_zone;
        if (drawn < out_cap) out_uids[drawn] = uid;
        drawn++;
        card_event_push(ctx, ZCSR_CARD_EVENT_DRAWN, uid, from_zone, to_zone, dst->owner, 0u);
    }
    if (out_count) *out_count = drawn;
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_shuffle(zcsr_CardContext *ctx, zcsr_card_zone_id zone_id) {
    zcsr_CardZone *z;
    uint32_t i;
    if (!ctx) return ZCSR_CARD_ERR_ARGUMENT;
    z = zone_mut(ctx, zone_id);
    if (!z) return ZCSR_CARD_ERR_NOT_FOUND;
    if (z->count < 2u) return ZCSR_CARD_OK;
    for (i = z->count - 1u; i > 0u; i--) {
        uint32_t j = zcsr_rng_u32(&ctx->rng) % (i + 1u);
        zcsr_card_uid tmp = z->uids[i];
        z->uids[i] = z->uids[j];
        z->uids[j] = tmp;
    }
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_mulligan(zcsr_CardContext *ctx, zcsr_card_zone_id hand_zone,
                                   zcsr_card_zone_id deck_zone, uint32_t count) {
    zcsr_CardZone *hand;
    zcsr_CardZone *deck;
    uint32_t i;
    zcsr_CardResult rc;
    if (!ctx || hand_zone == deck_zone) return ZCSR_CARD_ERR_ARGUMENT;
    hand = zone_mut(ctx, hand_zone);
    if (!hand) return ZCSR_CARD_ERR_NOT_FOUND;
    deck = zone_mut(ctx, deck_zone);
    if (!deck) return ZCSR_CARD_ERR_NOT_FOUND;
    if (count > hand->count) count = hand->count;
    if (count > ZCSR_CARD_MAX_CARDS_PER_ZONE - deck->count)
        count = ZCSR_CARD_MAX_CARDS_PER_ZONE - deck->count;
    for (i = 0u; i < count; i++) {
        zcsr_card_uid uid = hand->uids[hand->count - 1u];
        zcsr_Card *c;
        hand->count--;
        deck->uids[deck->count++] = uid;
        c = card_mut(ctx, uid);
        if (c) c->zone_id = deck_zone;
    }
    rc = zcsr_card_shuffle(ctx, deck_zone);
    if (rc != ZCSR_CARD_OK) return rc;
    {
        zcsr_card_uid drawn[ZCSR_CARD_MAX_CARDS_PER_ZONE];
        return zcsr_card_draw(ctx, deck_zone, hand_zone, count, drawn,
                              ZCSR_CARD_MAX_CARDS_PER_ZONE, NULL);
    }
}

zcsr_CardResult zcsr_card_add_stack(zcsr_CardContext *ctx, zcsr_card_uid uid, uint16_t count) {
    zcsr_Card *c;
    if (!ctx || count == 0u) return ZCSR_CARD_ERR_ARGUMENT;
    c = card_mut(ctx, uid);
    if (!c) return ZCSR_CARD_ERR_NOT_FOUND;
    if ((uint32_t)c->stack_count + (uint32_t)count > 65535u) return ZCSR_CARD_ERR_RANGE;
    c->stack_count = (uint16_t)(c->stack_count + count);
    card_event_push(ctx, ZCSR_CARD_EVENT_STACK_CHANGED, uid, c->zone_id, c->zone_id,
                    c->owner, c->stack_count);
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_remove_stack(zcsr_CardContext *ctx, zcsr_card_uid uid, uint16_t count) {
    zcsr_Card *c;
    if (!ctx || count == 0u) return ZCSR_CARD_ERR_ARGUMENT;
    c = card_mut(ctx, uid);
    if (!c) return ZCSR_CARD_ERR_NOT_FOUND;
    if (count >= c->stack_count) return ZCSR_CARD_ERR_RANGE;
    c->stack_count = (uint16_t)(c->stack_count - count);
    card_event_push(ctx, ZCSR_CARD_EVENT_STACK_CHANGED, uid, c->zone_id, c->zone_id,
                    c->owner, c->stack_count);
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_split_stack(zcsr_CardContext *ctx, zcsr_card_uid uid, uint16_t count,
                                      zcsr_card_uid *out_new_uid) {
    zcsr_Card *c;
    zcsr_card_uid new_uid = 0u;
    zcsr_CardResult rc;
    if (!ctx || !out_new_uid || count == 0u) return ZCSR_CARD_ERR_ARGUMENT;
    c = card_mut(ctx, uid);
    if (!c) return ZCSR_CARD_ERR_NOT_FOUND;
    if (count >= c->stack_count) return ZCSR_CARD_ERR_RANGE;
    rc = zcsr_card_create(ctx, c->definition_id, c->owner, c->cost, &new_uid);
    if (rc != ZCSR_CARD_OK) return rc;
    {
        zcsr_Card *nc = card_mut(ctx, new_uid);
        nc->stack_count = count;
    }
    c->stack_count = (uint16_t)(c->stack_count - count);
    /* Place the new stack in the same zone right after the source card. */
    if (c->zone_id != 0u) {
        zcsr_CardZone *z = zone_mut(ctx, c->zone_id);
        if (z) {
            if (z->count >= ZCSR_CARD_MAX_CARDS_PER_ZONE) {
                /* revert */
                zcsr_Card *nc = card_mut(ctx, new_uid);
                nc->alive = false;
                ctx->card_count--;
                c->stack_count = (uint16_t)(c->stack_count + count);
                return ZCSR_CARD_ERR_FULL;
            }
            z->uids[z->count++] = new_uid;
            {
                zcsr_Card *nc = card_mut(ctx, new_uid);
                nc->zone_id = c->zone_id;
            }
        }
    }
    card_event_push(ctx, ZCSR_CARD_EVENT_STACK_CHANGED, uid, c->zone_id, c->zone_id,
                    c->owner, c->stack_count);
    *out_new_uid = new_uid;
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_merge_stack(zcsr_CardContext *ctx, zcsr_card_uid src_uid,
                                      zcsr_card_uid dst_uid) {
    zcsr_Card *src;
    zcsr_Card *dst;
    if (!ctx || src_uid == dst_uid) return ZCSR_CARD_ERR_ARGUMENT;
    src = card_mut(ctx, src_uid);
    dst = card_mut(ctx, dst_uid);
    if (!src || !dst) return ZCSR_CARD_ERR_NOT_FOUND;
    if (src->definition_id != dst->definition_id) return ZCSR_CARD_ERR_RULE;
    if ((uint32_t)dst->stack_count + (uint32_t)src->stack_count > 65535u)
        return ZCSR_CARD_ERR_RANGE;
    dst->stack_count = (uint16_t)(dst->stack_count + src->stack_count);
    if (src->zone_id != 0u) {
        zcsr_CardZone *z = zone_mut(ctx, src->zone_id);
        if (z) (void)zone_remove_uid(z, src_uid, NULL);
    }
    src->alive = false;
    src->zone_id = 0u;
    if (ctx->card_count > 0u) ctx->card_count--;
    card_event_push(ctx, ZCSR_CARD_EVENT_STACK_CHANGED, dst_uid, dst->zone_id, dst->zone_id,
                    dst->owner, dst->stack_count);
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_top_card(const zcsr_CardContext *ctx, zcsr_card_zone_id zone_id,
                                   zcsr_card_uid *out_uid) {
    const zcsr_CardZone *z;
    if (!ctx || !out_uid) return ZCSR_CARD_ERR_ARGUMENT;
    z = zone_mut((zcsr_CardContext *)ctx, zone_id);
    if (!z) return ZCSR_CARD_ERR_NOT_FOUND;
    if (z->count == 0u) return ZCSR_CARD_ERR_STATE;
    *out_uid = z->uids[z->count - 1u];
    return ZCSR_CARD_OK;
}

void zcsr_card_set_mana(zcsr_CardContext *ctx, uint32_t player, uint32_t mana) {
    if (!ctx || player >= ZCSR_CARD_MAX_PLAYERS) return;
    ctx->state.mana[player] = mana;
}

zcsr_CardResult zcsr_card_set_phase(zcsr_CardContext *ctx, uint32_t phase) {
    if (!ctx) return ZCSR_CARD_ERR_ARGUMENT;
    if (ctx->state.phase == phase) return ZCSR_CARD_OK;
    ctx->state.phase = phase;
    card_event_push(ctx, ZCSR_CARD_EVENT_PHASE_CHANGED, 0u, 0u, 0u, ctx->state.current_player,
                    phase);
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_pass_priority(zcsr_CardContext *ctx) {
    if (!ctx) return ZCSR_CARD_ERR_ARGUMENT;
    if (ctx->state.player_count == 0u) return ZCSR_CARD_ERR_STATE;
    ctx->state.consecutive_passes++;
    ctx->state.priority_player =
        (ctx->state.priority_player + 1u) % ctx->state.player_count;
    if (ctx->state.consecutive_passes >= ctx->state.player_count) {
        ctx->state.consecutive_passes = 0u;
        ctx->state.current_player =
            (ctx->state.current_player + 1u) % ctx->state.player_count;
        ctx->state.priority_player = ctx->state.current_player;
        ctx->state.turn_number++;
        ctx->state.phase = 0u;
        card_event_push(ctx, ZCSR_CARD_EVENT_TURN_CHANGED, 0u, 0u, 0u,
                        ctx->state.current_player, ctx->state.turn_number);
    }
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_can_play(const zcsr_CardContext *ctx, zcsr_card_uid uid,
                                   uint32_t player, uint32_t required_phase,
                                   zcsr_card_zone_id target_zone) {
    const zcsr_Card *c = NULL;
    const zcsr_CardZone *hand = NULL;
    const zcsr_CardZone *target = NULL;
    zcsr_CardResult rc;
    if (!ctx || uid == 0u) return ZCSR_CARD_ERR_ARGUMENT;
    if (player >= ctx->state.player_count) return ZCSR_CARD_ERR_ARGUMENT;
    rc = zcsr_card_find(ctx, uid, &c);
    if (rc != ZCSR_CARD_OK) return rc;
    if (c->owner != player) return ZCSR_CARD_ERR_RULE;
    if (c->zone_id == 0u) return ZCSR_CARD_ERR_STATE;
    rc = zcsr_card_zone_find(ctx, c->zone_id, &hand);
    if (rc != ZCSR_CARD_OK) return rc;
    if (hand->kind != ZCSR_CARD_ZONE_HAND || hand->owner != player)
        return ZCSR_CARD_ERR_STATE;
    if (ctx->state.phase != required_phase) return ZCSR_CARD_ERR_STATE;
    if (target_zone == 0u) return ZCSR_CARD_ERR_RULE;
    rc = zcsr_card_zone_find(ctx, target_zone, &target);
    if (rc != ZCSR_CARD_OK) return rc;
    if (target->kind != ZCSR_CARD_ZONE_BOARD) return ZCSR_CARD_ERR_RULE;
    if (target->count >= ZCSR_CARD_MAX_CARDS_PER_ZONE) return ZCSR_CARD_ERR_FULL;
    if (ctx->state.mana[player] < c->cost) return ZCSR_CARD_ERR_RULE;
    return ZCSR_CARD_OK;
}

zcsr_CardResult zcsr_card_commit_placement(zcsr_CardContext *ctx, zcsr_card_uid uid,
                                           uint32_t player, uint32_t required_phase,
                                           zcsr_card_zone_id target_zone) {
    zcsr_CardResult rc;
    zcsr_Card *c;
    zcsr_CardZone *src;
    zcsr_CardZone *dst;
    uint32_t from_zone;
    if (!ctx) return ZCSR_CARD_ERR_ARGUMENT;
    rc = zcsr_card_can_play(ctx, uid, player, required_phase, target_zone);
    if (rc != ZCSR_CARD_OK) {
        card_event_push(ctx, ZCSR_CARD_EVENT_PLAY_REJECTED, uid, 0u, target_zone, player,
                        (uint32_t)rc);
        return rc;
    }
    c = card_mut(ctx, uid);
    if (!c) return ZCSR_CARD_ERR_NOT_FOUND;
    src = zone_mut(ctx, c->zone_id);
    dst = zone_mut(ctx, target_zone);
    if (!src || !dst) return ZCSR_CARD_ERR_STATE;
    from_zone = c->zone_id;
    if (!zone_remove_uid(src, uid, NULL)) return ZCSR_CARD_ERR_STATE;
    rc = zone_push_uid(dst, uid);
    if (rc != ZCSR_CARD_OK) {
        src->uids[src->count++] = uid;
        return rc;
    }
    c->zone_id = target_zone;
    ctx->state.mana[player] -= c->cost;
    card_event_push(ctx, ZCSR_CARD_EVENT_PLAY_ACCEPTED, uid, from_zone, target_zone, player,
                    c->cost);
    return ZCSR_CARD_OK;
}

uint32_t zcsr_card_event_count(const zcsr_CardContext *ctx) {
    return ctx ? ctx->event_count : 0u;
}

bool zcsr_card_event_get(const zcsr_CardContext *ctx, uint32_t index, zcsr_CardEvent *out_event) {
    uint32_t start;
    uint32_t pos;
    if (!ctx || !out_event || index >= ctx->event_count) return false;
    start = (ctx->event_next + ZCSR_CARD_MAX_EVENTS - ctx->event_count) % ZCSR_CARD_MAX_EVENTS;
    pos = (start + index) % ZCSR_CARD_MAX_EVENTS;
    *out_event = ctx->events[pos];
    return true;
}
