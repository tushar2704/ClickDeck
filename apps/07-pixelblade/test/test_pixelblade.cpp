#include <cassert>
#include <cstdio>
#include "pixelblade_engine.h"

using namespace clickdeck::pixelblade;

int main() {
    DungeonState ds;
    ds.generateFloor(0xCAFE1234u, 1);
    assert(ds.isWalkable(ds.px, ds.py));
    assert(ds.triggerParry());
    assert(!ds.triggerParry());  // cooldown active

    HighScore top[5]{};
    insertHighScore(top, 5, {500, 2, 1});
    insertHighScore(top, 5, {1200, 4, 2});
    assert(top[0].score == 1200 && top[1].score == 500);

    std::printf("PixelBlade native tests: ALL PASSED\n");
    return 0;
}
