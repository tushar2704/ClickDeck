#include <cassert>
#include <cstdio>
#include "partybox_logic.h"

using namespace clickdeck::partybox;

int main() {
    PartyLobby lobby;
    assert(lobby.joinPlayer("Alice", 100) == 0);
    assert(lobby.joinPlayer("Bob", 120) == 1);
    assert(lobby.addScore("Alice", 10, 200));
    assert(lobby.players[0].score == 10 && lobby.activeCount() == 2);

    uint8_t c4[6][7]{};
    c4[5][0] = c4[5][1] = c4[5][2] = c4[5][3] = 1;
    assert(checkConnect4Win(c4, 1));
    assert(!checkConnect4Win(c4, 2));

    std::printf("PartyBox AP native tests: ALL PASSED\n");
    return 0;
}
