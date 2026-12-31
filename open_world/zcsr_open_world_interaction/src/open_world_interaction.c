/* zcsr_tools / open_world / zcsr_open_world_interaction — implementation. */
#include "zcsr_open_world_interaction.h"

#include <math.h>

uint32_t zcsr_open_world_interaction_query(
    const zcsr_InteractionObject *objects, uint32_t object_count,
    float origin_x, float origin_y, float origin_z,
    float forward_x, float forward_y, float forward_z,
    float max_distance, float min_dot,
    uint32_t *out_indices, uint32_t out_cap) {
    uint32_t i, written = 0u;
    float f_len2;
    bool use_cone;
    if (!objects || !out_indices || out_cap == 0u ||
        !isfinite(max_distance) || max_distance <= 0.0f ||
        !isfinite(origin_x) || !isfinite(origin_y) || !isfinite(origin_z))
        return 0u;
    f_len2 = forward_x * forward_x + forward_y * forward_y + forward_z * forward_z;
    use_cone = isfinite(f_len2) && f_len2 > 1e-20f;
    {
        float f_len = use_cone ? sqrtf(f_len2) : 0.0f;
        for (i = 0u; i < object_count && written < out_cap; i++) {
            const zcsr_InteractionObject *o = &objects[i];
            float dx, dy, dz, d2, dist;
            if (!isfinite(o->x) || !isfinite(o->y) || !isfinite(o->z)) continue;
            dx = o->x - origin_x; dy = o->y - origin_y; dz = o->z - origin_z;
            d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > max_distance * max_distance) continue;
            if (use_cone && d2 > 1e-20f) {
                float dot;
                dist = sqrtf(d2);
                dot = (dx * forward_x + dy * forward_y + dz * forward_z) / (dist * f_len);
                if (dot < min_dot) continue;
            }
            out_indices[written++] = i;
        }
    }
    return written;
}
