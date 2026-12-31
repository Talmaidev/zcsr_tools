#ifndef ZCSR_OPEN_WORLD_INTERACTION_H
#define ZCSR_OPEN_WORLD_INTERACTION_H
/* zcsr_tools / open_world / zcsr_open_world_interaction — distance/forward-cone
 * filter over caller-provided object coordinates. Returns
 * object id + prompt id; no engine 3D collision, no occlusion, no heap. */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct zcsr_InteractionObject {
    uint32_t id;
    uint32_t prompt_id;
    float x, y, z;
} zcsr_InteractionObject;

/* Select objects within max_distance of the origin and inside the forward
 * cone (dot(normalize(to_object), normalize(forward)) >= min_dot, where
 * min_dot is the cosine of the half angle; pass -1.0 for a full sphere). A
 * zero forward vector disables the cone test. Results are written in input
 * order up to out_cap; returns the number written. */
uint32_t zcsr_open_world_interaction_query(
    const zcsr_InteractionObject *objects, uint32_t object_count,
    float origin_x, float origin_y, float origin_z,
    float forward_x, float forward_y, float forward_z,
    float max_distance, float min_dot,
    uint32_t *out_indices, uint32_t out_cap);

#ifdef __cplusplus
}
#endif
#endif /* ZCSR_OPEN_WORLD_INTERACTION_H */
