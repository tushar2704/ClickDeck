#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "slateos_logic.h"

using namespace clickdeck::slateos;

int main() {
    // 1. Shared clipboard bounds & clear
    SharedClipboard clip;
    assert(clip.empty());
    clip.set("hello slate");
    assert(std::strcmp(clip.get(), "hello slate") == 0);
    clip.clear();
    assert(clip.empty());

    // 2. Calculator shunting-yard evaluator
    double res = 0.0;
    assert(evalExpression("2 + 3 * 4", res) && std::fabs(res - 14.0) < 1e-6);
    assert(evalExpression("(2 + 3) * 4", res) && std::fabs(res - 20.0) < 1e-6);
    assert(evalExpression("2^10", res) && std::fabs(res - 1024.0) < 1e-6);
    assert(evalExpression("-5 + 12.5", res) && std::fabs(res - 7.5) < 1e-6);
    assert(!evalExpression("10 / 0", res));
    assert(!evalExpression("(2 + 3", res));

    // 3. Low-RAM Wi-Fi backoff
    WifiBackoff wb;
    wb.onDisconnect(1000);
    assert(wb.nextAttemptMs == 16000);
    assert(!wb.shouldRetry(15000, 200000));
    assert(!wb.shouldRetry(17000, 80000));  // heap too low
    assert(wb.shouldRetry(17000, 150000));
    wb.onConnected();
    assert(wb.attempts == 0);

    std::printf("SlateOS native tests: ALL PASSED\n");
    return 0;
}
