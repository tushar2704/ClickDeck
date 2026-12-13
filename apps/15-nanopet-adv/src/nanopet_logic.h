#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>

namespace clickdeck::nanopet {

enum class Stage : uint8_t { Egg = 0, Hatchling = 1, Spark = 2, CyberCat = 3 };

struct PetState {
    uint8_t hunger = 80;     // 0..100 (100 = full)
    uint8_t happy = 80;      // 0..100
    uint8_t energy = 85;     // 0..100
    uint8_t hygiene = 90;    // 0..100
    uint16_t coins = 20;
    uint32_t steps = 0;
    uint32_t ageSec = 0;
    bool sleeping = false;
    Stage stage = Stage::Egg;

    void updateStage() {
        if (ageSec >= 3600) stage = Stage::CyberCat;
        else if (ageSec >= 900) stage = Stage::Spark;
        else if (ageSec >= 120) stage = Stage::Hatchling;
        else stage = Stage::Egg;
    }

    void advanceSeconds(uint32_t dtSec) {
        ageSec += dtSec;
        uint32_t ticks = dtSec / 30;
        if (ticks == 0 && dtSec > 0) ticks = 0;
        for (uint32_t i = 0; i < ticks; ++i) {
            if (hunger > 0) --hunger;
            if (hygiene > 0 && (i & 1)) --hygiene;
            if (sleeping) {
                if (energy < 100) energy = static_cast<uint8_t>(energy + 2 > 100 ? 100 : energy + 2);
            } else {
                if (energy > 0) --energy;
                if (happy > 0 && hunger < 30) --happy;
            }
        }
        updateStage();
    }

    void feed() {
        hunger = static_cast<uint8_t>(hunger + 22 > 100 ? 100 : hunger + 22);
        if (coins >= 2) coins -= 2;
    }

    void play() {
        if (energy < 10) return;
        energy -= 10;
        happy = static_cast<uint8_t>(happy + 18 > 100 ? 100 : happy + 18);
        coins += 3;
    }

    void clean() {
        hygiene = 100;
        happy = static_cast<uint8_t>(happy + 6 > 100 ? 100 : happy + 6);
    }

    void onStep() {
        ++steps;
        if (steps % 10 == 0) {
            ++coins;
            if (happy < 100) ++happy;
        }
    }
};

class StepDetector {
public:
    bool feedSample(float ax, float ay, float az, uint32_t nowMs) {
        float mag = sqrtf(ax * ax + ay * ay + az * az);
        float delta = fabsf(mag - 1.0f);
        bool triggered = false;
        if (!above_ && delta > 0.28f && (nowMs - lastStepMs_ >= 260)) {
            above_ = true;
            lastStepMs_ = nowMs;
            triggered = true;
        } else if (above_ && delta < 0.12f) {
            above_ = false;
        }
        return triggered;
    }

private:
    bool above_ = false;
    uint32_t lastStepMs_ = 0;
};

}  // namespace clickdeck::nanopet
