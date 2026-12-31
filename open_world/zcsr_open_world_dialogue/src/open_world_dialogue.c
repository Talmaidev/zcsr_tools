/* zcsr_tools / open_world / zcsr_open_world_dialogue — implementation. */
#include "zcsr_open_world_dialogue.h"

#include <string.h>

static zcsr_DialogueNode *node_mut(zcsr_DialogueRunner *runner, uint32_t node_id) {
    uint32_t i;
    if (!runner || node_id == 0u) return NULL;
    for (i = 0u; i < runner->node_count; i++) {
        if (runner->nodes[i].node_id == node_id) return &runner->nodes[i];
    }
    return NULL;
}

void zcsr_open_world_dialogue_init(zcsr_DialogueRunner *runner,
                                   zcsr_OWDialogueConditionFn condition,
                                   zcsr_OWDialogueActionFn action, void *user) {
    if (!runner) return;
    memset(runner, 0, sizeof(*runner));
    runner->condition = condition;
    runner->action = action;
    runner->user = user;
}

bool zcsr_open_world_dialogue_add_node(zcsr_DialogueRunner *runner, uint32_t node_id,
                                       uint32_t default_next, uint32_t node_action_id) {
    zcsr_DialogueNode *n;
    if (!runner || node_id == 0u) return false;
    if (node_mut(runner, node_id) != NULL) return false;
    if (runner->node_count >= ZCSR_OW_DIALOGUE_MAX_NODES) return false;
    n = &runner->nodes[runner->node_count++];
    memset(n, 0, sizeof(*n));
    n->node_id = node_id;
    n->default_next = default_next;
    n->action_id = node_action_id;
    return true;
}

bool zcsr_open_world_dialogue_add_option(zcsr_DialogueRunner *runner, uint32_t node_id,
                                         uint32_t option_id, uint32_t next_node,
                                         uint32_t cond_id, uint32_t action_id) {
    zcsr_DialogueNode *n = node_mut(runner, node_id);
    uint32_t i;
    if (!n || option_id == 0u) return false;
    if (n->option_count >= ZCSR_OW_DIALOGUE_MAX_OPTIONS) return false;
    for (i = 0u; i < n->option_count; i++) {
        if (n->options[i].option_id == option_id) return false;
    }
    n->options[n->option_count].option_id = option_id;
    n->options[n->option_count].next_node = next_node;
    n->options[n->option_count].cond_id = cond_id;
    n->options[n->option_count].action_id = action_id;
    n->option_count++;
    return true;
}

const zcsr_DialogueNode *zcsr_open_world_dialogue_find(const zcsr_DialogueRunner *runner,
                                                       uint32_t node_id) {
    uint32_t i;
    if (!runner || node_id == 0u) return NULL;
    for (i = 0u; i < runner->node_count; i++) {
        if (runner->nodes[i].node_id == node_id) return &runner->nodes[i];
    }
    return NULL;
}

static bool option_available(const zcsr_DialogueRunner *runner, const zcsr_DialogueNode *n,
                             const zcsr_DialogueOption *o) {
    if (o->cond_id == 0u) return true;
    if (!runner->condition) return false;
    return runner->condition(runner->user, n->node_id, o->option_id);
}

static void fire(zcsr_DialogueRunner *runner, uint32_t node_id, uint32_t action_id) {
    if (action_id != 0u && runner->action) runner->action(runner->user, node_id, action_id);
}

static void enter_node(zcsr_DialogueRunner *runner, uint32_t node_id) {
    const zcsr_DialogueNode *n = zcsr_open_world_dialogue_find(runner, node_id);
    if (!n || node_id == 0u) {
        runner->active = false;
        runner->finished = true;
        runner->current_node = 0u;
        return;
    }
    runner->current_node = node_id;
    runner->active = true;
    runner->finished = false;
    fire(runner, node_id, n->action_id);
}

bool zcsr_open_world_dialogue_start(zcsr_DialogueRunner *runner, uint32_t node_id) {
    if (!runner || !zcsr_open_world_dialogue_find(runner, node_id)) return false;
    enter_node(runner, node_id);
    return runner->active;
}

uint32_t zcsr_open_world_dialogue_available_options(const zcsr_DialogueRunner *runner) {
    const zcsr_DialogueNode *n;
    uint32_t i, count = 0u;
    if (!runner || !runner->active) return 0u;
    n = zcsr_open_world_dialogue_find(runner, runner->current_node);
    if (!n) return 0u;
    for (i = 0u; i < n->option_count; i++) {
        if (option_available(runner, n, &n->options[i])) count++;
    }
    return count;
}

int zcsr_open_world_dialogue_available_index(const zcsr_DialogueRunner *runner,
                                             uint32_t raw_index) {
    const zcsr_DialogueNode *n;
    uint32_t i;
    int k = 0;
    if (!runner || !runner->active) return -1;
    n = zcsr_open_world_dialogue_find(runner, runner->current_node);
    if (!n || raw_index >= n->option_count) return -1;
    for (i = 0u; i < n->option_count; i++) {
        if (i == raw_index) return option_available(runner, n, &n->options[i]) ? k : -1;
        if (option_available(runner, n, &n->options[i])) k++;
    }
    return -1;
}

bool zcsr_open_world_dialogue_choose(zcsr_DialogueRunner *runner, uint32_t raw_option_index) {
    const zcsr_DialogueNode *n;
    zcsr_DialogueOption opt;
    if (!runner || !runner->active) return false;
    n = zcsr_open_world_dialogue_find(runner, runner->current_node);
    if (!n || raw_option_index >= n->option_count) return false;
    opt = n->options[raw_option_index];
    if (!option_available(runner, n, &opt)) return false;
    fire(runner, n->node_id, opt.action_id);
    {
        uint32_t next = opt.next_node != 0u ? opt.next_node : n->default_next;
        if (next == 0u) {
            runner->active = false;
            runner->finished = true;
            runner->current_node = 0u;
        } else {
            enter_node(runner, next);
        }
    }
    return true;
}

bool zcsr_open_world_dialogue_continue(zcsr_DialogueRunner *runner) {
    const zcsr_DialogueNode *n;
    uint32_t next;
    if (!runner || !runner->active) return false;
    n = zcsr_open_world_dialogue_find(runner, runner->current_node);
    if (!n || n->option_count != 0u) return false;
    next = n->default_next;
    if (next == 0u) {
        runner->active = false;
        runner->finished = true;
        runner->current_node = 0u;
    } else {
        enter_node(runner, next);
    }
    return true;
}
