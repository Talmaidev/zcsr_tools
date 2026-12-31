#ifndef ZCSR_OPEN_WORLD_DIALOGUE_H
#define ZCSR_OPEN_WORLD_DIALOGUE_H
/* zcsr_tools / open_world / zcsr_open_world_dialogue — dialogue graph runner
 * Nodes/options/condition callbacks/action callbacks; no
 * story text stored here, no heap, no UIM. */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZCSR_OW_DIALOGUE_MAX_NODES 64u
#define ZCSR_OW_DIALOGUE_MAX_OPTIONS 4u

typedef bool (*zcsr_OWDialogueConditionFn)(void *user, uint32_t node_id, uint32_t option_id);
typedef void (*zcsr_OWDialogueActionFn)(void *user, uint32_t node_id, uint32_t action_id);

typedef struct zcsr_DialogueOption {
    uint32_t option_id;
    uint32_t next_node;   /* 0 = end dialogue */
    uint32_t cond_id;     /* 0 = always available */
    uint32_t action_id;   /* 0 = none */
} zcsr_DialogueOption;

typedef struct zcsr_DialogueNode {
    uint32_t node_id;
    uint32_t default_next; /* used when an option's next_node is 0 */
    uint32_t action_id;    /* fired when the node is entered; 0 = none */
    uint32_t option_count;
    zcsr_DialogueOption options[ZCSR_OW_DIALOGUE_MAX_OPTIONS];
} zcsr_DialogueNode;

typedef struct zcsr_DialogueRunner {
    zcsr_DialogueNode nodes[ZCSR_OW_DIALOGUE_MAX_NODES];
    uint32_t node_count;
    uint32_t current_node;
    bool active;
    bool finished;
    zcsr_OWDialogueConditionFn condition;
    zcsr_OWDialogueActionFn action;
    void *user;
} zcsr_DialogueRunner;

void zcsr_open_world_dialogue_init(zcsr_DialogueRunner *runner,
                                   zcsr_OWDialogueConditionFn condition,
                                   zcsr_OWDialogueActionFn action, void *user);
/* Node ids must be non-zero and unique; option ids are unique within a node. */
bool zcsr_open_world_dialogue_add_node(zcsr_DialogueRunner *runner, uint32_t node_id,
                                       uint32_t default_next, uint32_t node_action_id);
bool zcsr_open_world_dialogue_add_option(zcsr_DialogueRunner *runner, uint32_t node_id,
                                         uint32_t option_id, uint32_t next_node,
                                         uint32_t cond_id, uint32_t action_id);
const zcsr_DialogueNode *zcsr_open_world_dialogue_find(const zcsr_DialogueRunner *runner,
                                                       uint32_t node_id);
/* Start at node_id: fires the node action and marks the runner active.
 * next_node 0 inside an option ends the dialogue. */
bool zcsr_open_world_dialogue_start(zcsr_DialogueRunner *runner, uint32_t node_id);
/* Number of options whose condition passes (cond_id 0 always passes). */
uint32_t zcsr_open_world_dialogue_available_options(const zcsr_DialogueRunner *runner);
/* Map a raw option index (position in current node) to an available index, or
 * -1 when the option is missing or its condition fails. */
int zcsr_open_world_dialogue_available_index(const zcsr_DialogueRunner *runner,
                                             uint32_t raw_index);
/* Choose the raw option index: checks condition, fires the option action,
 * moves to next_node (or default_next when next_node == 0; 0 ends). */
bool zcsr_open_world_dialogue_choose(zcsr_DialogueRunner *runner, uint32_t raw_option_index);
/* Leave the node when it has no options (runs default_next or ends). */
bool zcsr_open_world_dialogue_continue(zcsr_DialogueRunner *runner);

#ifdef __cplusplus
}
#endif
#endif /* ZCSR_OPEN_WORLD_DIALOGUE_H */
