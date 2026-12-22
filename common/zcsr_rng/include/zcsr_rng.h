#ifndef ZCSR_RNG_H
#define ZCSR_RNG_H

/* zcsr_tools / common / rng
 * Deterministic xorshift32 random numbers; the caller holds the state and
 * this module allocates no memory. It provides only a numeric sequence, no
 * game rules or random-event semantics. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t state;
} zcsr_rng;

void zcsr_rng_seed(zcsr_rng* rng, uint32_t seed);
uint32_t zcsr_rng_u32(zcsr_rng* rng);
float zcsr_rng_float(zcsr_rng* rng);

#ifdef __cplusplus
}
#endif

#endif /* ZCSR_RNG_H */
