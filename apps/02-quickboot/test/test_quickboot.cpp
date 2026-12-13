#include <cassert>
#include <cstdio>
#include <cstring>

#include "quickboot_logic.h"

using namespace clickdeck::quickboot;

int main() {
    // 1. Fuzzy score & ordering
    assert(fuzzyScore("sl", "01-slateos.bin") > 0);
    assert(fuzzyScore("pb", "pixelblade.bin") > 0);
    assert(fuzzyScore("zzz", "pixelblade.bin") < 0);
    assert(fuzzyScore("slate", "slate.bin") > fuzzyScore("slate", "my_super_long_slate_app.bin"));

    // 2. Favorites prioritization
    AppEntry apps[3]{
        {"alpha.bin", 1000, fnv1a32("alpha.bin"), false},
        {"slateos.bin", 2000, fnv1a32("slateos.bin"), false},
        {"cryptray.bin", 3000, fnv1a32("cryptray.bin"), true},
    };
    FilteredEntry out[3]{};
    size_t n = filterAndSortApps(apps, 3, "", out, 3);
    assert(n == 3);
    assert(out[0].index == 2);  // favorite first

    // 3. Toggle favorite hash
    uint32_t favs[kMaxFavs]{};
    uint8_t favCount = 0;
    assert(toggleFavHash(favs, favCount, apps[1].name_hash) == true);
    assert(favCount == 1);
    assert(isFavHash(favs, favCount, apps[1].name_hash));
    assert(toggleFavHash(favs, favCount, apps[1].name_hash) == false);
    assert(favCount == 0);

    std::printf("QuickBoot native tests: ALL PASSED\n");
    return 0;
}
