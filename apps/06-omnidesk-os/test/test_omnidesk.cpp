#include <cassert>
#include <cstdio>
#include <cstring>

#include "omnidesk_logic.h"

using namespace clickdeck::omnidesk;

int main() {
    // 1. PIN auth & token lifecycle
    PinAuthManager auth;
    auth.setPin("739201");
    assert(auth.verifyPin("739201"));
    assert(!auth.verifyPin("739200"));
    const char* tok = auth.issueToken(1000, 0xCAFEBABEu);
    assert(auth.validateToken(tok, 5000));
    assert(!auth.validateToken(tok, 4000000));

    // 2. Traversal guard
    char out[64]{};
    assert(safeJoinPath("/www", "/index.html", out, sizeof(out)));
    assert(std::strcmp(out, "/www/index.html") == 0);
    assert(!safeJoinPath("/www", "/../secrets.h", out, sizeof(out)));

    // 3. Offline keyword-vector Q&A scorer
    char qTerms[kMaxQueryTerms][16]{};
    size_t qn = tokenizeTerms("cardputer spi mutex sd", qTerms, kMaxQueryTerms);
    float s1 = scoreChunkKeywords(qTerms, qn, "Cardputer-Adv shares SPI bus between microSD and EXT Cap using a FreeRTOS mutex.");
    float s2 = scoreChunkKeywords(qTerms, qn, "Recipe for chocolate cake with vanilla frosting.");
    assert(s1 > s2 && s2 == 0.0f);

    std::printf("OmniDesk OS native tests: ALL PASSED\n");
    return 0;
}
