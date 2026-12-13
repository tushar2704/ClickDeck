#pragma once

#include <math.h>
#include <stdint.h>
#include <stddef.h>

namespace clickdeck::neonhorizon {

inline constexpr size_t kMaxGhostSamples = 600;  // 60s @ 10 Hz (~2.4 KB)

struct GhostSample {
    int16_t playerX_q8;  // -1.5..+1.5 scaled by 256
    uint16_t trackPos;   // integer track segment index
};

struct RacerState {
    float playerX = 0.0f;     // -1.0 .. +1.0 road width
    float speed = 0.0f;       // 0 .. 180 km/h
    float distance = 0.0f;
    float curve = 0.0f;
    uint32_t lapMs = 0;
    uint32_t bestLapMs = 0;
    uint16_t lap = 1;
    bool offRoad = false;

    static float trackCurvatureAt(float dist) {
        int seg = static_cast<int>(dist / 120.0f) % 8;
        static constexpr float kCurves[8] = {0.0f, 0.55f, 0.9f, 0.0f, -0.7f, -0.4f, 0.65f, 0.0f};
        return kCurves[seg < 0 ? 0 : seg];
    }

    void step(float dtSec, float steerInput, bool accel, bool brake) {
        if (accel) speed += 95.0f * dtSec;
        else if (brake) speed -= 150.0f * dtSec;
        else speed -= 35.0f * dtSec;

        offRoad = fabsf(playerX) > 1.05f;
        float maxSpd = offRoad ? 75.0f : 180.0f;
        if (speed < 0.0f) speed = 0.0f;
        if (speed > maxSpd) speed = maxSpd;

        curve = trackCurvatureAt(distance);
        float speedNorm = speed / 180.0f;
        playerX += steerInput * (1.8f * speedNorm + 0.15f) * dtSec;
        playerX -= curve * speedNorm * 0.85f * dtSec;
        if (playerX < -1.6f) playerX = -1.6f;
        if (playerX > 1.6f) playerX = 1.6f;

        distance += speed * dtSec * 0.65f;
        lapMs += static_cast<uint32_t>(dtSec * 1000.0f);
        if (distance >= 960.0f) {
            distance -= 960.0f;
            if (bestLapMs == 0 || lapMs < bestLapMs) bestLapMs = lapMs;
            lapMs = 0;
            ++lap;
        }
    }
};

}  // namespace clickdeck::neonhorizon
