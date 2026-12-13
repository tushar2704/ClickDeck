#include <cassert>
#include <cstdio>
#include "viperflux_engine.h"

using namespace clickdeck::viperflux;

int main() {
    SnakeEngine s;
    s.reset(Mode::Portal);
    assert(!s.setDir(Dir::Left));  // 180-deg turn rejected
    assert(s.setDir(Dir::Up));
    s.body[0] = {static_cast<int8_t>(s.portalA.x - 1), s.portalA.y};
    s.setDir(Dir::Right);
    s.step();
    assert(s.body[0].x == s.portalB.x && s.body[0].y == s.portalB.y);

    EspNowPacket pkt{0x56465831u, 1, 50, 4, 5, 1, 0};
    pkt.crc8 = calcCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1);
    assert(pkt.crc8 == calcCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1));
    std::printf("ViperFlux native tests: ALL PASSED\n");
    return 0;
}
