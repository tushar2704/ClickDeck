#include <cassert>
#include <cstdio>
#include "deepcore_engine.h"

using namespace clickdeck::deepcore;

int main() {
    MineWorld mw;
    mw.generate(0x123456u);
    assert(mw.moveOrDig(0, 1));
    assert(mw.st.py == 1);
    assert(mw.detonateSeismic());
    assert(mw.st.charges == 1);
    assert(mw.inTorchLight(mw.st.px, mw.st.py));
    assert(!mw.inTorchLight(mw.st.px + 10, mw.st.py));

    std::printf("DeepCore Miner native tests: ALL PASSED\n");
    return 0;
}
