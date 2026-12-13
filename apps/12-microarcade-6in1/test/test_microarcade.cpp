#include <cassert>
#include <cstdio>
#include "microarcade_logic.h"

using namespace clickdeck::microarcade;

int main() {
    uint16_t row[4] = {2, 2, 4, 0};
    assert(slideMergeRow(row) == 4 && row[0] == 4 && row[1] == 4 && row[2] == 0);

    uint8_t bag[7]{};
    uint32_t rng = 0x12345u;
    fill7Bag(bag, rng);
    bool seen[7]{};
    for (int i = 0; i < 7; ++i) seen[bag[i]] = true;
    for (int i = 0; i < 7; ++i) assert(seen[i]);

    uint8_t board[16][10]{};
    for (int x = 0; x < 10; ++x) board[15][x] = 1;
    assert(clearFullLines(board) == 1);
    assert(circleRectHit(10, 10, 3, 8, 8, 10, 10));

    std::printf("MicroArcade 6-in-1 native tests: ALL PASSED\n");
    return 0;
}
