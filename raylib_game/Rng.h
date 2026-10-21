#pragma once
// =============================================================================
//  Rng.h  -  a small seeded random number generator (PCG32).
//  The simulation never uses rand(): every random choice comes from an Rng with
//  a known seed, so the same seed always replays the same round.
// =============================================================================
#include <cstdint>

class Rng {
public:
    explicit Rng(uint64_t seed = 1) { reseed(seed); }

    void reseed(uint64_t seed) {
        state = 0;
        increment = (seed << 1u) | 1u;
        next();
        state += seed * 0x9E3779B97F4A7C15ull + 0x2545F4914F6CDD1Dull;
        next();
    }

    uint32_t next() {
        uint64_t old = state;
        state = old * 6364136223846793005ull + increment;
        uint32_t xorshifted = (uint32_t)(((old >> 18u) ^ old) >> 27u);
        uint32_t rot = (uint32_t)(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
    }

    float uniform() { return (next() >> 8) * (1.0f / 16777216.0f); }          // 0 <= x < 1
    float range(float min, float max) { return min + (max - min) * uniform(); }
    int   below(int n) { return n <= 0 ? 0 : (int)(next() % (uint32_t)n); }

private:
    uint64_t state;
    uint64_t increment;
};
