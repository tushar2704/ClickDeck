#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace clickdeck::microarcade {

// 1. 2048 Merge helper (slides & merges one 4-element row left)
inline uint32_t slideMergeRow(uint16_t row[4]) {
    uint16_t tmp[4]{};
    int k = 0;
    for (int i = 0; i < 4; ++i) {
        if (row[i] != 0) tmp[k++] = row[i];
    }
    uint32_t gained = 0;
    uint16_t out[4]{};
    int o = 0;
    for (int i = 0; i < k; ++i) {
        if (i + 1 < k && tmp[i] == tmp[i + 1]) {
            out[o++] = static_cast<uint16_t>(tmp[i] * 2);
            gained += out[o - 1];
            ++i;
        } else {
            out[o++] = tmp[i];
        }
    }
    memcpy(row, out, sizeof(out));
    return gained;
}

// 2. Falling Blocks 7-bag generator
inline void fill7Bag(uint8_t bag[7], uint32_t& rng) {
    for (uint8_t i = 0; i < 7; ++i) bag[i] = i;
    for (int i = 6; i > 0; --i) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        int j = static_cast<int>(rng % static_cast<uint32_t>(i + 1));
        uint8_t t = bag[i]; bag[i] = bag[j]; bag[j] = t;
    }
}

// 3. Falling Blocks line clearer (10x16 board)
inline int clearFullLines(uint8_t board[16][10]) {
    int cleared = 0;
    for (int y = 15; y >= 0; --y) {
        bool full = true;
        for (int x = 0; x < 10; ++x) if (!board[y][x]) { full = false; break; }
        if (full) {
            ++cleared;
            for (int r = y; r > 0; --r) memcpy(board[r], board[r - 1], 10);
            memset(board[0], 0, 10);
            ++y;
        }
    }
    return cleared;
}

// 4. Brick Breaker AABB collision helper
inline bool circleRectHit(float cx, float cy, float r, float rx, float ry, float rw, float rh) {
    float nx = cx < rx ? rx : (cx > rx + rw ? rx + rw : cx);
    float ny = cy < ry ? ry : (cy > ry + rh ? ry + rh : cy);
    float dx = cx - nx, dy = cy - ny;
    return dx * dx + dy * dy <= r * r;
}

}  // namespace clickdeck::microarcade
