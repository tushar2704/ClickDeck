#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace clickdeck::cryptray {

inline constexpr int kMapDim = 16;
inline constexpr int32_t kFpShift = 16;
inline constexpr int32_t kFpOne = 1 << kFpShift;

// 256-entry sin LUT in Q16.16 (generated via integer polynomial / precomputed)
inline int32_t fpSin(uint8_t angle256) {
    // Clean-room Bhaskara-like integer sine approximation for 256-step circle
    int q = angle256 & 63;
    int quad = (angle256 >> 6) & 3;
    int x = (quad & 1) ? (64 - q) : q;
    // x in [0..64] -> sin(x * pi / 128) in Q16.16
    int32_t x2 = x * x;
    int32_t s = (x * 1608) - ((x * x2 * 402) >> 12);
    if (s > kFpOne) s = kFpOne;
    return (quad >= 2) ? -s : s;
}

inline int32_t fpCos(uint8_t angle256) {
    return fpSin(static_cast<uint8_t>(angle256 + 64));
}

inline int32_t fpMul(int32_t a, int32_t b) {
    return static_cast<int32_t>((static_cast<int64_t>(a) * b) >> kFpShift);
}

inline int32_t fpDiv(int32_t a, int32_t b) {
    if (b == 0) return 0x7FFFFFFF;
    return static_cast<int32_t>((static_cast<int64_t>(a) << kFpShift) / b);
}

struct RayHit {
    int32_t perpDistFp;  // Q16.16
    uint8_t tileType;
    uint8_t side;        // 0 = X-side, 1 = Y-side
    uint8_t texU;        // 0..15
};

struct CryptMap {
    uint8_t cells[kMapDim][kMapDim]{};

    void loadDefault() {
        static const char* kDef[16] = {
            "1111111111111111",
            "1000001000000001",
            "1022001003300201",
            "1020000000000201",
            "1000001000000001",
            "1110111002201101",
            "1000000002000001",
            "1030000000000301",
            "1030022000020301",
            "1000020000020001",
            "1110111001110111",
            "1000000000000001",
            "1022000330002201",
            "1000000000000001",
            "1000000000000001",
            "1111111111111111",
        };
        for (int y = 0; y < kMapDim; ++y)
            for (int x = 0; x < kMapDim; ++x)
                cells[y][x] = static_cast<uint8_t>(kDef[y][x] - '0');
    }

    bool parseCmap(const char* data, size_t len) {
        if (!data || len < 16 * 16) return false;
        int row = 0, col = 0;
        for (size_t i = 0; i < len && row < kMapDim; ++i) {
            char c = data[i];
            if (c >= '0' && c <= '9') {
                cells[row][col++] = static_cast<uint8_t>(c - '0');
                if (col == kMapDim) { col = 0; ++row; }
            }
        }
        return row == kMapDim;
    }

    RayHit castRayFp(int32_t posX, int32_t posY, int32_t rayDirX, int32_t rayDirY) const {
        int mapX = posX >> kFpShift;
        int mapY = posY >> kFpShift;

        int32_t deltaDistX = (rayDirX == 0) ? 0x3FFFFFFF : fpDiv(kFpOne, rayDirX < 0 ? -rayDirX : rayDirX);
        int32_t deltaDistY = (rayDirY == 0) ? 0x3FFFFFFF : fpDiv(kFpOne, rayDirY < 0 ? -rayDirY : rayDirY);

        int stepX, stepY;
        int32_t sideDistX, sideDistY;

        if (rayDirX < 0) {
            stepX = -1;
            sideDistX = fpMul(posX - (mapX << kFpShift), deltaDistX);
        } else {
            stepX = 1;
            sideDistX = fpMul(((mapX + 1) << kFpShift) - posX, deltaDistX);
        }
        if (rayDirY < 0) {
            stepY = -1;
            sideDistY = fpMul(posY - (mapY << kFpShift), deltaDistY);
        } else {
            stepY = 1;
            sideDistY = fpMul(((mapY + 1) << kFpShift) - posY, deltaDistY);
        }

        uint8_t hitTile = 1;
        uint8_t side = 0;
        for (int iter = 0; iter < 32; ++iter) {
            if (sideDistX < sideDistY) {
                sideDistX += deltaDistX;
                mapX += stepX;
                side = 0;
            } else {
                sideDistY += deltaDistY;
                mapY += stepY;
                side = 1;
            }
            if (mapX < 0 || mapY < 0 || mapX >= kMapDim || mapY >= kMapDim) break;
            if (cells[mapY][mapX] > 0) {
                hitTile = cells[mapY][mapX];
                break;
            }
        }

        int32_t perp = (side == 0) ? (sideDistX - deltaDistX) : (sideDistY - deltaDistY);
        if (perp < 4096) perp = 4096;
        int32_t wallPos = (side == 0) ? (posY + fpMul(perp, rayDirY)) : (posX + fpMul(perp, rayDirX));
        uint8_t u = static_cast<uint8_t>((wallPos >> (kFpShift - 4)) & 15);
        return {perp, hitTile, side, u};
    }
};

}  // namespace clickdeck::cryptray
