#ifndef ZCSR_CARD_H
#define ZCSR_CARD_H
/* zcsr_tools / card / zcsr_card — card game domain pack.
 *
 * Pure C17 state machine, caller-owned fixed storage, no heap, no UIM
 * dependency. Generic collectible-card rules only: zones, stacks, turns,
 * priority passes, play gating and event ring. No effect DSL, damage,
 * keyword rules, victory conditions or decklist import format.
 * zcsr_tools / card / zcsr_card — 卡牌领域包。
 * 纯 C17 状态机、调用方持有固定存储、无堆、不依赖 UIM。 */
#include <stdbool.h>
#include <stdint.h>

#include "zcsr_rng.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t zcsr_card_uid;
typedef uint32_t zcsr_card_definition_id;
typedef uint32_t zcsr_card_zone_id;

#define ZCSR_CARD_MAX_CARDS 512u
#define ZCSR_CARD_MAX_ZONES 16u
#define ZCSR_CARD_MAX_CARDS_PER_ZONE 128u
#define ZCSR_CARD_MAX_PLAYERS 8u
#define ZCSR_CARD_MAX_EVENTS 64u

typedef enum zcsr_CardResult {
    ZCSR_CARD_OK = 0,
    ZCSR_CARD_ERR_ARGUMENT,
    ZCSR_CARD_ERR_FULL,
    ZCSR_CARD_ERR_RANGE,
    ZCSR_CARD_ERR_NOT_FOUND,
    ZCSR_CARD_ERR_STATE,
    ZCSR_CARD_ERR_RULE,
    ZCSR_CARD_ERR_NOMEM
} zcsr_CardResult;

typedef enum zcsr_CardZoneKind {
    ZCSR_CARD_ZONE_NONE = 0,
    ZCSR_CARD_ZONE_DECK,
    ZCSR_CARD_ZONE_HAND,
    ZCSR_CARD_ZONE_DISCARD,
    ZCSR_CARD_ZONE_EXHAUST,
    ZCSR_CARD_ZONE_BOARD
} zcsr_CardZoneKind;

typedef enum zcsr_CardEventKind {
    ZCSR_CARD_EVENT_DRAWN = 0,
    ZCSR_CARD_EVENT_MOVED,
    ZCSR_CARD_EVENT_STACK_CHANGED,
    ZCSR_CARD_EVENT_TURN_CHANGED,
    ZCSR_CARD_EVENT_PHASE_CHANGED,
    ZCSR_CARD_EVENT_PLAY_ACCEPTED,
    ZCSR_CARD_EVENT_PLAY_REJECTED
} zcsr_CardEventKind;

typedef struct zcsr_Card {
    bool alive;
    zcsr_card_uid uid;
    zcsr_card_definition_id definition_id;
    zcsr_card_zone_id zone_id;
    uint32_t owner;
    uint32_t cost;
    uint16_t stack_count;
} zcsr_Card;

typedef struct zcsr_CardZone {
    zcsr_card_zone_id id;
    zcsr_CardZoneKind kind;
    uint32_t owner;
    zcsr_card_uid uids[ZCSR_CARD_MAX_CARDS_PER_ZONE];
    uint32_t count;
} zcsr_CardZone;

typedef struct zcsr_CardEvent {
    zcsr_CardEventKind kind;
    zcsr_card_uid uid;
    zcsr_card_zone_id from_zone;
    zcsr_card_zone_id to_zone;
    uint32_t player;
    uint32_t amount;
} zcsr_CardEvent;

typedef struct zcsr_CardState {
    uint32_t player_count;
    uint32_t current_player;
    uint32_t priority_player;
    uint32_t consecutive_passes;
    uint32_t turn_number;
    uint32_t phase;
    uint32_t mana[ZCSR_CARD_MAX_PLAYERS];
} zcsr_CardState;

typedef struct zcsr_CardContext {
    zcsr_Card cards[ZCSR_CARD_MAX_CARDS];
    uint32_t card_count;
    zcsr_card_uid next_uid;
    zcsr_CardZone zones[ZCSR_CARD_MAX_ZONES];
    uint32_t zone_count;
    zcsr_card_zone_id next_zone_id;
    zcsr_CardState state;
    zcsr_CardEvent events[ZCSR_CARD_MAX_EVENTS];
    uint32_t event_count;
    uint32_t event_next;
    uint32_t dropped_count;
    zcsr_rng rng;
} zcsr_CardContext;

void zcsr_card_context_init(zcsr_CardContext *ctx, uint32_t player_count, uint32_t rng_seed);
zcsr_CardResult zcsr_card_zone_create(zcsr_CardContext *ctx, zcsr_CardZoneKind kind,
                                      uint32_t owner, zcsr_card_zone_id *out_zone_id);
zcsr_CardResult zcsr_card_create(zcsr_CardContext *ctx, zcsr_card_definition_id definition_id,
                                 uint32_t owner, uint32_t cost, zcsr_card_uid *out_uid);
zcsr_CardResult zcsr_card_find(const zcsr_CardContext *ctx, zcsr_card_uid uid,
                               const zcsr_Card **out_card);
zcsr_CardResult zcsr_card_zone_find(const zcsr_CardContext *ctx, zcsr_card_zone_id zone_id,
                                    const zcsr_CardZone **out_zone);

/* Move a card between zones (destination capacity checked). */
zcsr_CardResult zcsr_card_move(zcsr_CardContext *ctx, zcsr_card_uid uid, zcsr_card_zone_id to_zone);
zcsr_CardResult zcsr_card_discard(zcsr_CardContext *ctx, zcsr_card_uid uid,
                                  zcsr_card_zone_id discard_zone);
zcsr_CardResult zcsr_card_reorder(zcsr_CardContext *ctx, zcsr_card_zone_id zone_id,
                                  zcsr_card_uid uid, uint32_t new_index);
/* Draw from the top (end of the uid list) of a zone; stops early when the
 * source becomes empty or the destination is full. */
zcsr_CardResult zcsr_card_draw(zcsr_CardContext *ctx, zcsr_card_zone_id from_zone,
                               zcsr_card_zone_id to_zone, uint32_t count,
                               zcsr_card_uid *out_uids, uint32_t out_cap, uint32_t *out_count);
/* Shuffle using the context's deterministic xorshift state. */
zcsr_CardResult zcsr_card_shuffle(zcsr_CardContext *ctx, zcsr_card_zone_id zone_id);
/* Mulligan: move up to count hand cards back into the deck, shuffle, draw the
 * same number of replacements. */
zcsr_CardResult zcsr_card_mulligan(zcsr_CardContext *ctx, zcsr_card_zone_id hand_zone,
                                   zcsr_card_zone_id deck_zone, uint32_t count);

zcsr_CardResult zcsr_card_add_stack(zcsr_CardContext *ctx, zcsr_card_uid uid, uint16_t count);
zcsr_CardResult zcsr_card_remove_stack(zcsr_CardContext *ctx, zcsr_card_uid uid, uint16_t count);
zcsr_CardResult zcsr_card_split_stack(zcsr_CardContext *ctx, zcsr_card_uid uid, uint16_t count,
                                      zcsr_card_uid *out_new_uid);
zcsr_CardResult zcsr_card_merge_stack(zcsr_CardContext *ctx, zcsr_card_uid src_uid,
                                      zcsr_card_uid dst_uid);
zcsr_CardResult zcsr_card_top_card(const zcsr_CardContext *ctx, zcsr_card_zone_id zone_id,
                                   zcsr_card_uid *out_uid);

void zcsr_card_set_mana(zcsr_CardContext *ctx, uint32_t player, uint32_t mana);
zcsr_CardResult zcsr_card_set_phase(zcsr_CardContext *ctx, uint32_t phase);
/* Advance the priority window; when every player has passed in a row the turn
 * advances to the next player and the consecutive pass counter resets. */
zcsr_CardResult zcsr_card_pass_priority(zcsr_CardContext *ctx);

/* Gate: card exists and belongs to the play phase, player's phase matches
 * required_phase, target_zone is an existing BOARD zone (0 means no target
 * required, allowed only when the card's cost is 0? no: target_zone must be a
 * BOARD zone), and player mana covers the card cost. */
zcsr_CardResult zcsr_card_can_play(const zcsr_CardContext *ctx, zcsr_card_uid uid,
                                   uint32_t player, uint32_t required_phase,
                                   zcsr_card_zone_id target_zone);
/* Atomic placement: validate, deduct mana, move from its HAND zone to the
 * BOARD target zone, emit PLAY_ACCEPTED; rejection emits PLAY_REJECTED and
 * leaves state unchanged. */
zcsr_CardResult zcsr_card_commit_placement(zcsr_CardContext *ctx, zcsr_card_uid uid,
                                           uint32_t player, uint32_t required_phase,
                                           zcsr_card_zone_id target_zone);

/* Event ring (64): oldest-first indexing; newest events are dropped when full
 * and dropped_count is incremented without rolling back committed state. */
uint32_t zcsr_card_event_count(const zcsr_CardContext *ctx);
bool zcsr_card_event_get(const zcsr_CardContext *ctx, uint32_t index, zcsr_CardEvent *out_event);

#ifdef __cplusplus
}
#endif
#endif /* ZCSR_CARD_H */
