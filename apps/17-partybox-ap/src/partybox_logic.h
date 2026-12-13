#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace clickdeck::partybox {

inline constexpr size_t kMaxPlayers = 8;
inline constexpr size_t kGameCount = 12;

inline constexpr const char* kGameNames[kGameCount] = {
    "Trivia", "Reaction Duel", "Drawing", "Word Scramble",
    "Connect 4", "Chess", "Pong", "Tic-Tac-Toe",
    "Memory Match", "RPS Tourney", "Hot Potato", "Color Tap"
};

struct PlayerSlot {
    char name[16];
    int32_t score;
    uint32_t lastSeenMs;
    bool active;
};

struct TriviaItem {
    char q[72];
    char a[24];
    char b[24];
    char c[24];
    uint8_t correctIdx;  // 0..2
};

class PartyLobby {
public:
    PlayerSlot players[kMaxPlayers]{};
    uint8_t activeGame = 0;
    uint16_t round = 1;

    int joinPlayer(const char* name, uint32_t nowMs) {
        if (!name || !name[0]) return -1;
        for (size_t i = 0; i < kMaxPlayers; ++i) {
            if (players[i].active && strcmp(players[i].name, name) == 0) {
                players[i].lastSeenMs = nowMs;
                return static_cast<int>(i);
            }
        }
        for (size_t i = 0; i < kMaxPlayers; ++i) {
            if (!players[i].active) {
                players[i].active = true;
                strncpy(players[i].name, name, 15);
                players[i].name[15] = '\0';
                players[i].score = 0;
                players[i].lastSeenMs = nowMs;
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    bool addScore(const char* name, int32_t delta, uint32_t nowMs) {
        int idx = joinPlayer(name, nowMs);
        if (idx < 0) return false;
        players[idx].score += delta;
        return true;
    }

    size_t activeCount() const {
        size_t n = 0;
        for (const auto& p : players) if (p.active) ++n;
        return n;
    }
};

// Connect 4 win check (6 rows x 7 cols)
inline bool checkConnect4Win(const uint8_t board[6][7], uint8_t player) {
    for (int r = 0; r < 6; ++r) {
        for (int c = 0; c < 7; ++c) {
            if (board[r][c] != player) continue;
            if (c + 3 < 7 && board[r][c + 1] == player && board[r][c + 2] == player && board[r][c + 3] == player) return true;
            if (r + 3 < 6 && board[r + 1][c] == player && board[r + 2][c] == player && board[r + 3][c] == player) return true;
            if (r + 3 < 6 && c + 3 < 7 && board[r + 1][c + 1] == player && board[r + 2][c + 2] == player && board[r + 3][c + 3] == player) return true;
            if (r + 3 < 6 && c - 3 >= 0 && board[r + 1][c - 1] == player && board[r + 2][c - 2] == player && board[r + 3][c - 3] == player) return true;
        }
    }
    return false;
}

}  // namespace clickdeck::partybox
