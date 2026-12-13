#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace clickdeck::pixelblade {

inline constexpr int kMapW = 32;
inline constexpr int kMapH = 24;
inline constexpr int kTilePx = 16;
inline constexpr int kMaxEnemies = 12;

enum Tile : uint8_t {
    TileWall = 0,
    TileFloor = 1,
    TileStairs = 2,
    TileChest = 3,
};

struct Enemy {
    float x, y;
    int8_t hp;
    uint8_t stunTicks;
    bool active;
};

struct HighScore {
    uint32_t score;
    uint16_t floor;
    uint32_t seed;
};

inline uint32_t xorshift32(uint32_t& s) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

class DungeonState {
public:
    uint8_t grid[kMapH][kMapW]{};
    float px = 0, py = 0;
    int8_t dirX = 1, dirY = 0;
    int hp = 6, maxHp = 6;
    uint32_t score = 0;
    uint16_t floor = 1;
    uint32_t seed = 0x5EED1234u;
    uint16_t parryTicks = 0;
    uint16_t parryCooldown = 0;
    uint16_t slashTicks = 0;
    Enemy enemies[kMaxEnemies]{};

    void generateFloor(uint32_t baseSeed, uint16_t flr) {
        seed = baseSeed ^ (flr * 2654435761u);
        if (seed == 0) seed = 0x13579BDFu;
        floor = flr;
        memset(grid, TileWall, sizeof(grid));
        memset(enemies, 0, sizeof(enemies));

        struct Room { int x, y, w, h, cx, cy; };
        Room rooms[5]{};
        for (int i = 0; i < 5; ++i) {
            int rw = 4 + static_cast<int>(xorshift32(seed) % 5);
            int rh = 4 + static_cast<int>(xorshift32(seed) % 4);
            int rx = 1 + static_cast<int>(xorshift32(seed) % static_cast<uint32_t>(kMapW - rw - 2));
            int ry = 1 + static_cast<int>(xorshift32(seed) % static_cast<uint32_t>(kMapH - rh - 2));
            rooms[i] = {rx, ry, rw, rh, rx + rw / 2, ry + rh / 2};
            for (int y = ry; y < ry + rh; ++y)
                for (int x = rx; x < rx + rw; ++x)
                    grid[y][x] = TileFloor;
            if (i > 0) {
                int cx = rooms[i - 1].cx, cy = rooms[i - 1].cy;
                while (cx != rooms[i].cx) {
                    grid[cy][cx] = TileFloor;
                    cx += (rooms[i].cx > cx) ? 1 : -1;
                }
                while (cy != rooms[i].cy) {
                    grid[cy][cx] = TileFloor;
                    cy += (rooms[i].cy > cy) ? 1 : -1;
                }
            }
        }

        px = static_cast<float>(rooms[0].cx * kTilePx + 8);
        py = static_cast<float>(rooms[0].cy * kTilePx + 8);
        grid[rooms[4].cy][rooms[4].cx] = TileStairs;
        grid[rooms[2].cy][rooms[2].cx] = TileChest;

        int eCount = 3 + (flr > 6 ? 6 : flr);
        for (int i = 0; i < eCount && i < kMaxEnemies; ++i) {
            const auto& r = rooms[1 + (i % 4)];
            enemies[i].x = static_cast<float>((r.x + 1 + (i % (r.w - 1))) * kTilePx);
            enemies[i].y = static_cast<float>((r.y + 1 + (i % (r.h - 1))) * kTilePx);
            enemies[i].hp = static_cast<int8_t>(2 + (flr / 3));
            enemies[i].stunTicks = 0;
            enemies[i].active = true;
        }
    }

    bool isWalkable(float wx, float wy) const {
        int tx = static_cast<int>(wx) / kTilePx;
        int ty = static_cast<int>(wy) / kTilePx;
        if (tx < 0 || ty < 0 || tx >= kMapW || ty >= kMapH) return false;
        return grid[ty][tx] != TileWall;
    }

    bool movePlayer(float dx, float dy) {
        if (dx != 0 || dy != 0) {
            dirX = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
            dirY = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
        }
        bool moved = false;
        if (isWalkable(px + dx, py)) { px += dx; moved = true; }
        if (isWalkable(px, py + dy)) { py += dy; moved = true; }
        int tx = static_cast<int>(px) / kTilePx;
        int ty = static_cast<int>(py) / kTilePx;
        if (grid[ty][tx] == TileChest) {
            grid[ty][tx] = TileFloor;
            score += 50 * floor;
            if (hp < maxHp) ++hp;
        }
        return moved;
    }

    bool triggerParry() {
        if (parryCooldown > 0) return false;
        parryTicks = 18;
        parryCooldown = 45;
        return true;
    }

    int triggerSlash() {
        slashTicks = 8;
        int hits = 0;
        float sx = px + dirX * 14.0f;
        float sy = py + dirY * 14.0f;
        for (auto& e : enemies) {
            if (!e.active) continue;
            float dx = e.x - sx, dy = e.y - sy;
            if (dx * dx + dy * dy < 20.0f * 20.0f) {
                e.hp -= 2;
                ++hits;
                if (e.hp <= 0) {
                    e.active = false;
                    score += 25 * floor;
                }
            }
        }
        return hits;
    }

    bool onStairs() const {
        int tx = static_cast<int>(px) / kTilePx;
        int ty = static_cast<int>(py) / kTilePx;
        return grid[ty][tx] == TileStairs;
    }

    void stepEnemies() {
        if (parryTicks > 0) --parryTicks;
        if (parryCooldown > 0) --parryCooldown;
        if (slashTicks > 0) --slashTicks;

        for (auto& e : enemies) {
            if (!e.active) continue;
            if (e.stunTicks > 0) { --e.stunTicks; continue; }
            float dx = px - e.x, dy = py - e.y;
            float d2 = dx * dx + dy * dy;
            if (d2 < 90.0f * 90.0f && d2 > 4.0f) {
                float spd = 0.75f;
                float nx = e.x + (dx > 0 ? spd : -spd);
                float ny = e.y + (dy > 0 ? spd : -spd);
                if (isWalkable(nx, e.y)) e.x = nx;
                if (isWalkable(e.x, ny)) e.y = ny;
            }
            if (d2 < 12.0f * 12.0f) {
                if (parryTicks > 0) {
                    e.stunTicks = 45;
                    score += 15;
                } else if (hp > 0) {
                    --hp;
                    e.stunTicks = 25;
                }
            }
        }
    }
};

inline void insertHighScore(HighScore* board, size_t maxN, const HighScore& entry) {
    for (size_t i = 0; i < maxN; ++i) {
        if (entry.score > board[i].score) {
            for (size_t j = maxN - 1; j > i; --j) board[j] = board[j - 1];
            board[i] = entry;
            return;
        }
    }
}

}  // namespace clickdeck::pixelblade
