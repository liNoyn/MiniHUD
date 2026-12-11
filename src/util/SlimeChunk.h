// SPDX-License-Identifier: LGPL-3.0-only
// Bedrock slime chunks. Unlike Java (where MiniHUD needs the world seed), the
// Bedrock rule depends on the chunk coordinates only: MT19937 seeded with
// (x * 0x1f1f1f1f) ^ z, first output modulo 10 == 0. The shortened MT seeding
// (only state words 0, 1 and 397 are needed for the first output) follows
// amatouhake/Lamium (LGPL-3.0) src/features/information/SlimeChunk.h.
#pragma once

#include <cstdint>

namespace minihud {

inline std::uint32_t mt19937FirstOutput(std::uint32_t seed) {
    std::uint32_t word = seed, first = seed, second = 0;
    for (std::uint32_t i = 1; i <= 397; ++i) {
        word = 1812433253u * (word ^ (word >> 30)) + i;
        if (i == 1) second = word;
    }
    std::uint32_t y = (first & 0x80000000u) | (second & 0x7fffffffu);
    y               = word ^ (y >> 1) ^ ((y & 1u) ? 0x9908b0dfu : 0u);
    y ^= y >> 11;
    y ^= (y << 7) & 0x9d2c5680u;
    y ^= (y << 15) & 0xefc60000u;
    return y ^ (y >> 18);
}

inline bool isSlimeChunk(int chunkX, int chunkZ) {
    auto seed = static_cast<std::uint32_t>(chunkX) * 0x1f1f1f1fu ^ static_cast<std::uint32_t>(chunkZ);
    return mt19937FirstOutput(seed) % 10 == 0;
}

inline bool canSlimeSpawnAt(int blockX, int blockZ) { return isSlimeChunk(blockX >> 4, blockZ >> 4); }

} // namespace minihud
