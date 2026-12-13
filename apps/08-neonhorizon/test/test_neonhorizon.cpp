#include <cassert>
#include <cstdio>
#include "neonhorizon_engine.h"

using namespace clickdeck::neonhorizon;

int main() {
    RacerState r;
    for (int i = 0; i < 60; ++i) r.step(0.05f, 0.0f, true, false);
    assert(r.speed > 100.0f && r.distance > 0.0f);
    std::printf("NeonHorizon native tests: ALL PASSED\n");
    return 0;
}
