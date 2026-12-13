#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "advbasic_vm.h"

using namespace clickdeck::advbasic;

struct MockHal : public IBasicHal {
    std::vector<std::string> printed;
    int circles = 0;
    int sounds = 0;

    void printText(const char* s) override { printed.emplace_back(s); }
    void cls(uint16_t) override {}
    void plot(int, int, uint16_t) override {}
    void line(int, int, int, int, uint16_t) override {}
    void rect(int, int, int, int, uint16_t) override {}
    void circle(int, int, int, uint16_t) override { ++circles; }
    void drawText(int, int, const char*, uint16_t) override {}
    void sound(uint16_t, uint32_t) override { ++sounds; }
    void readImu(double& ax, double& ay, double& az) override { ax = 0.1; ay = -0.2; az = 1.0; }
    int readGrove(uint8_t, uint8_t) override { return 42; }
    int batteryPct() override { return 88; }
    uint32_t millisNow() override { return 1234; }
    char pollKeyChar() override { return 'K'; }
    bool checkBreak() override { return false; }
};

int main() {
    MockHal hal;
    BasicVm vm;

    // 1. MML note-to-Hz check
    assert(noteToHz('A', false, 4) == 440);
    assert(noteToHz('C', false, 4) == 262);

    // 2. Program execution: FOR loop + GOSUB + hardware keywords
    vm.setLine(10, "LET S = 0");
    vm.setLine(20, "FOR I = 1 TO 4");
    vm.setLine(30, "LET S = S + I");
    vm.setLine(40, "NEXT I");
    vm.setLine(50, "GOSUB 200");
    vm.setLine(60, "IMU(X, Y, Z)");
    vm.setLine(70, "LET G = GROVE_READ(32, 1)");
    vm.setLine(80, "PLAY \"C4E4\"");
    vm.setLine(90, "PRINT \"SUM=\"; S");
    vm.setLine(100, "END");
    vm.setLine(200, "CIRCLE 120, 60, 20, 14");
    vm.setLine(210, "RETURN");

    assert(vm.run(hal));
    assert(std::fabs(vm.getVar('S') - 10.0) < 1e-6);
    assert(std::fabs(vm.getVar('Z') - 1.0) < 1e-6);
    assert(std::fabs(vm.getVar('G') - 42.0) < 1e-6);
    assert(hal.circles == 1);
    assert(hal.sounds == 2);
    assert(hal.printed.size() == 1 && hal.printed[0] == "SUM= 10");

    std::printf("AdvBASIC native tests: ALL PASSED\n");
    return 0;
}
