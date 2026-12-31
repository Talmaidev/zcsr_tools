/* test_open_world_interaction.c — interaction filter contract. */
#include "zcsr_open_world_interaction.h"

#include <stdio.h>

static int fails = 0;
#define CK(label, cond) do { if (!(cond)) { printf("FAIL: %s\n", label); fails++; } } while (0)

int main(void) {
    zcsr_InteractionObject objects[4];
    uint32_t out[4];
    uint32_t n;
    objects[0].id = 1u; objects[0].prompt_id = 11u; objects[0].x = 2.0f; objects[0].y = 0.0f; objects[0].z = 0.0f; /* in front, near */
    objects[1].id = 2u; objects[1].prompt_id = 12u; objects[1].x = 0.0f; objects[1].y = 0.0f; objects[1].z = -2.0f; /* behind */
    objects[2].id = 3u; objects[2].prompt_id = 13u; objects[2].x = 10.0f; objects[2].y = 0.0f; objects[2].z = 0.0f; /* too far */
    objects[3].id = 4u; objects[3].prompt_id = 14u; objects[3].x = 1.0f; objects[3].y = 0.0f; objects[3].z = 1.0f; /* in 45° cone */
    /* +x forward, 60° half-angle cone (cos=0.5), radius 5 */
    n = zcsr_open_world_interaction_query(objects, 4u, 0.0f, 0.0f, 0.0f,
                                          1.0f, 0.0f, 0.0f, 5.0f, 0.5f, out, 4u);
    CK("two hits", n == 2u && out[0] == 0u && out[1] == 3u);
    CK("prompt id lookup", objects[out[0]].prompt_id == 11u);
    /* narrow cone excludes 45° object */
    n = zcsr_open_world_interaction_query(objects, 4u, 0.0f, 0.0f, 0.0f,
                                          1.0f, 0.0f, 0.0f, 5.0f, 0.9f, out, 4u);
    CK("narrow cone one hit", n == 1u && out[0] == 0u);
    /* full sphere with zero forward */
    n = zcsr_open_world_interaction_query(objects, 4u, 0.0f, 0.0f, 0.0f,
                                          0.0f, 0.0f, 0.0f, 5.0f, -1.0f, out, 4u);
    CK("sphere hits 3", n == 3u && out[0] == 0u && out[1] == 1u && out[2] == 3u);
    /* out_cap truncates */
    n = zcsr_open_world_interaction_query(objects, 4u, 0.0f, 0.0f, 0.0f,
                                          0.0f, 0.0f, 0.0f, 5.0f, -1.0f, out, 1u);
    CK("cap 1", n == 1u);
    /* invalid args */
    n = zcsr_open_world_interaction_query(objects, 4u, 0.0f, 0.0f, 0.0f,
                                          1.0f, 0.0f, 0.0f, 0.0f, 0.5f, out, 4u);
    CK("zero distance rejected", n == 0u);
    n = zcsr_open_world_interaction_query(NULL, 4u, 0.0f, 0.0f, 0.0f,
                                          1.0f, 0.0f, 0.0f, 5.0f, 0.5f, out, 4u);
    CK("null objects rejected", n == 0u);
    printf("open_world_interaction: %s (%d failures)\n", fails == 0 ? "PASS" : "FAIL", fails);
    return fails == 0 ? 0 : 1;
}
