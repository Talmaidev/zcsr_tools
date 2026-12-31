/* test_open_world_dialogue.c — dialogue graph runner contract. */
#include "zcsr_open_world_dialogue.h"

#include <stdio.h>

static int fails = 0;
#define CK(label, cond) do { if (!(cond)) { printf("FAIL: %s\n", label); fails++; } } while (0)

typedef struct { int actions[8]; int count; bool allow_hidden; } Fixture;

static bool cond_cb(void *user, uint32_t node_id, uint32_t option_id) {
    Fixture *f = (Fixture *)user;
    (void)node_id;
    return !(option_id == 2u && !f->allow_hidden);
}

static void action_cb(void *user, uint32_t node_id, uint32_t action_id) {
    Fixture *f = (Fixture *)user;
    if (f->count < 8) f->actions[f->count++] = (int)(node_id * 100u + action_id);
}

int main(void) {
    zcsr_DialogueRunner r;
    Fixture f = { {0}, 0, false };
    zcsr_open_world_dialogue_init(&r, cond_cb, action_cb, &f);
    CK("add n1", zcsr_open_world_dialogue_add_node(&r, 1u, 0u, 10u));
    CK("add n2", zcsr_open_world_dialogue_add_node(&r, 2u, 0u, 20u));
    CK("add n3", zcsr_open_world_dialogue_add_node(&r, 3u, 0u, 0u));
    CK("dup node rejected", !zcsr_open_world_dialogue_add_node(&r, 1u, 0u, 0u));
    CK("n1 opt a", zcsr_open_world_dialogue_add_option(&r, 1u, 1u, 2u, 0u, 11u));
    CK("n1 opt b cond", zcsr_open_world_dialogue_add_option(&r, 1u, 2u, 3u, 1u, 12u));
    CK("n1 opt c end", zcsr_open_world_dialogue_add_option(&r, 1u, 3u, 0u, 0u, 13u));
    CK("n2 opt to n3", zcsr_open_world_dialogue_add_option(&r, 2u, 1u, 3u, 0u, 0u));
    CK("dup option rejected", !zcsr_open_world_dialogue_add_option(&r, 1u, 1u, 0u, 0u, 0u));
    CK("n1 has 3 options", zcsr_open_world_dialogue_find(&r, 1u)->option_count == 3u);
    CK("start n1", zcsr_open_world_dialogue_start(&r, 1u));
    CK("node action fired", f.count == 1 && f.actions[0] == 110);
    CK("2 available (cond hides b)", zcsr_open_world_dialogue_available_options(&r) == 2u);
    CK("hidden raw 1 has no available idx", zcsr_open_world_dialogue_available_index(&r, 1u) == -1);
    CK("raw 0 available idx 0", zcsr_open_world_dialogue_available_index(&r, 0u) == 0);
    CK("raw 2 avail idx 1", zcsr_open_world_dialogue_available_index(&r, 2u) == 1);
    CK("choose hidden rejected", !zcsr_open_world_dialogue_choose(&r, 1u));
    CK("choose a", zcsr_open_world_dialogue_choose(&r, 0u));
    CK("now at n2", r.current_node == 2u && r.active);
    CK("option action fired", f.count == 3 && f.actions[1] == 111);
    CK("n2 action fired", f.count == 3 && f.actions[2] == 220);
    CK("choose to n3", zcsr_open_world_dialogue_choose(&r, 0u));
    CK("at n3", r.current_node == 3u && r.active);
    CK("continue ends", zcsr_open_world_dialogue_continue(&r) && !r.active && r.finished);
    CK("cannot choose after finish", !zcsr_open_world_dialogue_choose(&r, 0u));
    /* condition now allows hidden branch, ending via option next_node 0 */
    f.allow_hidden = true;
    f.count = 0;
    CK("restart", zcsr_open_world_dialogue_start(&r, 1u));
    CK("3 available", zcsr_open_world_dialogue_available_options(&r) == 3u);
    CK("choose end option", zcsr_open_world_dialogue_choose(&r, 2u));
    CK("ended", !r.active && r.finished && r.current_node == 0u);
    CK("end action fired", f.count == 2 && f.actions[1] == 113);
    printf("open_world_dialogue: %s (%d failures)\n", fails == 0 ? "PASS" : "FAIL", fails);
    return fails == 0 ? 0 : 1;
}
