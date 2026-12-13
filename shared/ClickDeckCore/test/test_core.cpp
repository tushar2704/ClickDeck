#include <cassert>
#include <cstdio>
#include <cstring>

#include "ClickDeckCore.h"

using namespace clickdeck;

int main() {
    // 1. Verify palette constants & 5 themes
    assert(kScreenW == 240 && kScreenH == 135);
    assert(kStatusBarH == 16 && kHintBarH == 14 && kBodyH == 105);
    assert(kThemes[0].bg == rgb565(0x0B, 0x0F, 0x14));
    for (int i = 0; i < 5; ++i) {
        assert(kThemes[i].name != nullptr && std::strlen(kThemes[i].name) > 0);
    }

    // 2. Verify TCA8418 key mapping
    assert(mapKeyAction('c', true, false, false, false, false, false) == NavAction::ToggleDim);
    assert(mapKeyAction('p', true, false, false, false, false, false) == NavAction::Screenshot);
    assert(mapKeyAction('`', true, false, false, false, false, false) == NavAction::ReturnBootHub);
    assert(mapKeyAction(';', true, false, false, false, false, false) == NavAction::Up);
    assert(mapKeyAction('.', true, false, false, false, false, false) == NavAction::Down);
    assert(mapKeyAction(',', true, false, false, false, false, false) == NavAction::Left);
    assert(mapKeyAction('/', true, false, false, false, false, false) == NavAction::Right);
    assert(mapKeyAction(0, false, false, true, false, false, false) == NavAction::Enter);
    assert(mapKeyAction(0, false, false, false, true, false, false) == NavAction::Backspace);
    assert(mapKeyAction('a', false, false, false, false, false, false) == NavAction::Char);

    // 3. Verify NVSStore native mock roundtrips
    NvsStore nvs;
    assert(nvs.begin("clk_test", false));
    assert(nvs.putU8("theme", 3));
    assert(nvs.getU8("theme", 0) == 3);
    assert(nvs.putU32("boot_cnt", 42));
    assert(nvs.getU32("boot_cnt", 0) == 42);
    assert(nvs.putStr("last", "/apps/slateos.bin"));
    char buf[64]{};
    assert(nvs.getStr("last", buf, sizeof(buf)));
    assert(std::strcmp(buf, "/apps/slateos.bin") == 0);
    uint8_t blob[4] = {1, 2, 3, 4};
    assert(nvs.putBytes("fav", blob, 4) == 4);
    uint8_t outBlob[4]{};
    assert(nvs.getBytes("fav", outBlob, 4) == 4);
    assert(std::memcmp(blob, outBlob, 4) == 0);
    nvs.end();

    std::printf("ClickDeckCore native tests: ALL PASSED\n");
    return 0;
}
