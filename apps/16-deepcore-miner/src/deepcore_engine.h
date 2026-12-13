#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace clickdeck::deepcore {

inline constexpr int kMineW = 20;
inline constexpr int kMineH = 64;

enum OreTile : uint8_t {
    Empty = 0,
    Dirt = 1,
    Basalt = 2,
    Coal = 3,
    Copper = 4,
    Gold = 5,
    Sapphire = 6,
    CoreShard = 7,
    Bedrock = 8,
};

struct MinerSave {
    uint32_t magic;  // 0x44434D31 ('DCM1')
    int16_t px, py;
    uint32_t credits;
    uint16_t bag;
    uint16_t bagCap;
    uint8_t torchRad;
    uint8_t drillLvl;
    uint8_t charges;
    uint8_t grid[kMineH][kMineW];
};

inline uint16_t oreValue(uint8_t t) {
    switch (t) {
        case Coal: return 10;
        case Copper: return 25;
        case Gold: return 60;
        case Sapphire: return 140;
        case CoreShard: return 300;
        default: return 0;
    }
}

class MineWorld {
public:
    MinerSave st{};

    void generate(uint32_t seed) {
        memset(&st, 0, sizeof(st));
        st.magic = 0x44434D31u;
        st.px = kMineW / 2;
        st.py = 0;
        st.bagCap = 12;
        st.torchRad = 4;
        st.drillLvl = 1;
        st.charges = 2;

        for (int y = 1; y < kMineH; ++y) {
            for (int x = 0; x < kMineW; ++x) {
                seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
                uint32_t r = seed % 100;
                if (y == kMineH - 1) st.grid[y][x] = Bedrock;
                else if (y < 16) st.grid[y][x] = (r < 18) ? Coal : ((r < 25) ? Copper : Dirt);
                else if (y < 34) st.grid[y][x] = (r < 12) ? Gold : ((r < 28) ? Copper : Basalt);
                else if (y < 50) st.grid[y][x] = (r < 14) ? Sapphire : ((r < 30) ? Gold : Basalt);
                else st.grid[y][x] = (r < 16) ? CoreShard : ((r < 32) ? Sapphire : Basalt);
            }
        }
    }

    bool moveOrDig(int dx, int dy) {
        int nx = st.px + dx;
        int ny = st.py + dy;
        if (nx < 0 || nx >= kMineW || ny < 0 || ny >= kMineH) return false;
        uint8_t t = st.grid[ny][nx];
        if (t == Bedrock) return false;
        if (t != Empty) {
            uint16_t val = oreValue(t);
            if (val > 0 && st.bag < st.bagCap) {
                ++st.bag;
                st.credits += val;
            }
            st.grid[ny][nx] = Empty;
        }
        st.px = static_cast<int16_t>(nx);
        st.py = static_cast<int16_t>(ny);
        if (st.py == 0) st.bag = 0;  // empty pack at surface
        return true;
    }

    bool detonateSeismic() {
        if (st.charges == 0) return false;
        --st.charges;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int x = st.px + dx, y = st.py + dy;
                if (x >= 0 && x < kMineW && y >= 1 && y < kMineH - 1) {
                    uint16_t v = oreValue(st.grid[y][x]);
                    if (v > 0 && st.bag < st.bagCap) { ++st.bag; st.credits += v; }
                    st.grid[y][x] = Empty;
                }
            }
        }
        return true;
    }

    bool buyUpgrade(uint8_t kind) {
        uint32_t cost = (kind == 0) ? 100 : (kind == 1 ? 120 : 80);
        if (st.credits < cost) return false;
        st.credits -= cost;
        if (kind == 0 && st.torchRad < 8) ++st.torchRad;
        else if (kind == 1) st.bagCap += 6;
        else if (kind == 2) ++st.charges;
        return true;
    }

    bool inTorchLight(int x, int y) const {
        int dx = x - st.px, dy = y - st.py;
        return (dx * dx + dy * dy) <= (st.torchRad * st.torchRad);
    }
};

}  // namespace clickdeck::deepcore
