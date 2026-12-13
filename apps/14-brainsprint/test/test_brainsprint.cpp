#include <cassert>
#include <cstdio>
#include "brainsprint_logic.h"

using namespace clickdeck::brainsprint;

int main() {
    AdaptiveEngine eng;
    Problem p1{"12 + 8 = ?", 20, false};
    assert(eng.submitAnswer(p1, "20", 800));
    assert(eng.submitAnswer(p1, "20", 700));
    assert(eng.submitAnswer(p1, "20", 600));
    assert(eng.tier == 2 && eng.streak == 3);

    Problem p2{"DEC 255 -> HEX?", 255, true};
    assert(eng.submitAnswer(p2, "FF", 900));
    assert(!eng.submitAnswer(p2, "FE", 900));
    assert(eng.streak == 0 && eng.tier == 1);

    std::printf("BrainSprint native tests: ALL PASSED\n");
    return 0;
}
