#include <cassert>
#include <cstdio>
#include "nanopet_logic.h"

using namespace clickdeck::nanopet;

int main() {
    PetState pet;
    pet.advanceSeconds(150);
    assert(pet.stage == Stage::Hatchling);
    pet.feed();
    assert(pet.hunger == 97);

    StepDetector sd;
    assert(sd.feedSample(0.0f, 0.0f, 1.45f, 300));
    assert(!sd.feedSample(0.0f, 0.0f, 1.45f, 350));  // debounce
    assert(!sd.feedSample(0.0f, 0.0f, 1.02f, 400));  // reset
    assert(sd.feedSample(0.0f, 0.0f, 1.45f, 700));   // second step

    std::printf("NanoPet ADV native tests: ALL PASSED\n");
    return 0;
}
