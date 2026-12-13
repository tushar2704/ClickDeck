#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace clickdeck::viperflux {

inline constexpr int kGridW = 30;
inline constexpr int kGridH = 13;
inline constexpr int kMaxLen = 128;

enum class Mode : uint8_t { Classic = 0, Portal = 1, GravityTilt = 2 };
enum class Dir : uint8_t { Right = 0, Down = 1, Left = 2, Up = 3 };

struct Pt { int8_t x, y; };

struct EspNowPacket {
    uint32_t magic;  // 0x56465831 ('VFX1')
    uint16_t seq;
    uint16_t score;
    int8_t headX;
    int8_t headY;
    uint8_t alive;
    uint8_t crc8;
};

inline uint8_t calcCrc8(const uint8_t* data, size_t len) {
    uint8_t crc = 0x5A;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x07) : static_cast<uint8_t>(crc << 1);
    }
    return crc;
}

class SnakeEngine {
public:
    Pt body[kMaxLen]{};
    int len = 4;
    Dir dir = Dir::Right;
    Dir nextDir = Dir::Right;
    Pt food{20, 6};
    Pt portalA{7, 3};
    Pt portalB{22, 9};
    uint16_t score = 0;
    bool alive = true;
    Mode mode = Mode::Classic;
    uint32_t rng = 0x9E3779B9u;

    void reset(Mode m) {
        mode = m;
        len = 4;
        dir = Dir::Right;
        nextDir = Dir::Right;
        score = 0;
        alive = true;
        for (int i = 0; i < len; ++i) body[i] = {static_cast<int8_t>(10 - i), 6};
        spawnFood();
    }

    bool setDir(Dir d) {
        // Reject 180-degree reversal
        if ((static_cast<int>(dir) ^ 2) == static_cast<int>(d)) return false;
        nextDir = d;
        return true;
    }

    bool step() {
        if (!alive) return false;
        dir = nextDir;
        Pt head = body[0];
        if (dir == Dir::Right) ++head.x;
        else if (dir == Dir::Left) --head.x;
        else if (dir == Dir::Down) ++head.y;
        else if (dir == Dir::Up) --head.y;

        if (head.x < 0) head.x = kGridW - 1;
        if (head.x >= kGridW) head.x = 0;
        if (head.y < 0) head.y = kGridH - 1;
        if (head.y >= kGridH) head.y = 0;

        if (mode == Mode::Portal) {
            if (head.x == portalA.x && head.y == portalA.y) head = portalB;
            else if (head.x == portalB.x && head.y == portalB.y) head = portalA;
        }

        for (int i = 0; i < len - 1; ++i) {
            if (body[i].x == head.x && body[i].y == head.y) {
                alive = false;
                return false;
            }
        }

        bool ate = (head.x == food.x && head.y == food.y);
        if (ate && len < kMaxLen) ++len;
        for (int i = len - 1; i > 0; --i) body[i] = body[i - 1];
        body[0] = head;

        if (ate) {
            score += 10;
            spawnFood();
        }
        return ate;
    }

private:
    void spawnFood() {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        food.x = static_cast<int8_t>(rng % kGridW);
        food.y = static_cast<int8_t>((rng >> 8) % kGridH);
    }
};

}  // namespace clickdeck::viperflux
