#include <cassert>
#include <cstdio>
#include "cryptray_engine.h"

using namespace clickdeck::cryptray;

int main() {
    CryptMap m;
    m.loadDefault();
    RayHit h = m.castRayFp(2 * kFpOne, 2 * kFpOne, kFpOne, 0);
    assert(h.perpDistFp > 0 && h.tileType > 0);
    assert(fpCos(0) > 60000);
    std::printf("CryptRay 3D native tests: ALL PASSED\n");
    return 0;
}
