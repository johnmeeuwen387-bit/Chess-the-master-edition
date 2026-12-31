#include "modes.h"
#include <stdio.h>
#include <string.h>

static const ChessPuzzle kPuzzles[4] = {
    {
        1,
        "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 2 3",
        "f3g5",
        "Tal warp: aim at f7"
    },
    {
        2,
        "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4",
        "h5f7",
        "Queen check on f7"
    },
    {
        3,
        "6k1/5ppp/8/8/8/8/5PPP/4R1K1 w - - 0 1",
        "e1e8",
        "Back-rank invasion"
    },
    {
        4,
        "r2qkb1r/ppp2ppp/2n5/3pP1B1/3P4/2N5/PPP2PPP/R2QKBNR b KQkq - 0 6",
        "d8g5",
        "Challenge the bishop"
    }
};

static const char *kStudyLines[4][6] = {
    { "e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "" },
    { "d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "" },
    { "e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "" },
    { "g1f3", "g8f6", "c2c4", "g7g6", "b1c3", "" }
};

static void move_to_uci(ChessMove m, char out[8]) {
    out[0] = (char)('a' + (m.from % 8));
    out[1] = (char)('1' + (m.from / 8));
    out[2] = (char)('a' + (m.to % 8));
    out[3] = (char)('1' + (m.to / 8));
    if (m.promo >= 2 && m.promo <= 5) {
        static const char pc[6] = {0, 0, 'n', 'b', 'r', 'q'};
        out[4] = pc[m.promo];
        out[5] = '\0';
    } else {
        out[4] = '\0';
    }
}

void Modes_Init(ModeState *m) {
    memset(m, 0, sizeof(*m));
    m->rushTimerSec = 90;
    m->puzzleCount = 4;
    memcpy(m->puzzles, kPuzzles, sizeof(kPuzzles));
    snprintf(m->lastBlindSan, sizeof(m->lastBlindSan), "-");
}

void Clock_Init(ClockState *c, int baseSec, int incrementSec) {
    c->whiteMs = baseSec * 1000;
    c->blackMs = baseSec * 1000;
    c->incrementMs = incrementSec * 1000;
    c->flaggedSide = 0;
}

void Clock_OnMove(ClockState *c, int sideJustMoved) {
    int incMs = c->incrementMs;
    if (sideJustMoved > 0) c->whiteMs += incMs;
    else c->blackMs += incMs;
}

void Clock_Tick(ClockState *c, int sideToMove, int elapsedMs) {
    if (c->flaggedSide != 0) return;
    if (sideToMove > 0) {
        c->whiteMs -= elapsedMs;
        if (c->whiteMs <= 0) { c->whiteMs = 0; c->flaggedSide = 1; }
    } else {
        c->blackMs -= elapsedMs;
        if (c->blackMs <= 0) { c->blackMs = 0; c->flaggedSide = -1; }
    }
}

void Modes_Enter(ModeState *m, UIMode mode, ChessState *game) {
    m->boardHidden = (mode == MODE_BLIND);
    if (mode == MODE_PUZZLES) {
        m->rushTimerSec = 90;
        m->rushScore = 0;
        m->puzzleStreak = 0;
        m->currentPuzzleIdx = 0;
        Chess_LoadFEN(game, kPuzzles[0].fen);
    } else if (mode == MODE_STUDY) {
        m->studyPly = 0;
        m->studyCompleted = false;
        Chess_Init(game);
    } else if (mode == MODE_BLIND) {
        m->blindPoints = 0;
        m->boardHidden = true;
    }
}

void Modes_Tick(ModeState *m, int elapsedMs) {
    static int accumMs = 0;
    accumMs += elapsedMs;
    while (accumMs >= 1000) {
        accumMs -= 1000;
        if (m->rushTimerSec > 0) m->rushTimerSec--;
    }
}

const ChessPuzzle *Modes_GetPuzzle(const ModeState *m) {
    return &kPuzzles[m->currentPuzzleIdx % 4];
}

bool Modes_CheckPuzzleMove(ModeState *m, ChessMove move, ChessState *game) {
    char uci[8];
    move_to_uci(move, uci);
    const ChessPuzzle *p = Modes_GetPuzzle(m);
    if (strcmp(uci, p->bestUci) == 0) {
        m->puzzleStreak++;
        m->rushScore += 10 + (m->puzzleStreak / 3) * 5;
        if (m->rushScore > m->rushBest) m->rushBest = m->rushScore;
        m->rushTimerSec += 5;
        m->currentPuzzleIdx = (m->currentPuzzleIdx + 1) % 4;
        Chess_LoadFEN(game, kPuzzles[m->currentPuzzleIdx].fen);
        return true;
    }
    m->puzzleStreak = 0;
    m->rushTimerSec = (m->rushTimerSec > 10) ? (m->rushTimerSec - 10) : 0;
    return false;
}

bool Modes_CheckStudyMove(ModeState *m, ChessMove move, ChessState *game) {
    (void)game;
    char uci[8];
    move_to_uci(move, uci);
    const char *expected = kStudyLines[m->studyLineIdx % 4][m->studyPly];
    if (expected[0] == '\0') {
        m->studyCompleted = true;
        return true;
    }
    if (strcmp(uci, expected) == 0) {
        m->studyPly++;
        if (kStudyLines[m->studyLineIdx % 4][m->studyPly][0] == '\0') {
            m->studyCompleted = true;
        }
        return true;
    }
    return false;
}

void Modes_RevealBlind(ModeState *m) {
    m->boardHidden = false;
    if (m->blindPoints > 0) m->blindPoints--;
}

const char *Modes_BlindRank(int points) {
    if (points >= 40) return "GRANDMASTER ECHO";
    if (points >= 25) return "GOTHAM TACTICIAN";
    if (points >= 12) return "STARLIGHT SCOUT";
    return "CADET";
}

bool Modes_PickBotOpeningMove(BotId style, const ChessState *game, ChessMove *outMove) {
    if (!game || !outMove) return false;
    if (game->sideToMove != SIDE_BLACK) return false;

    ChessMove legal[256];
    int count = Chess_GenerateLegal(game, legal, 256);
    if (count <= 0) return false;

    const char *target = NULL;
    if (game->moveCount == 1) {
        if (style == BOT_TAL_1100) target = "c7c5";
        else if (style == BOT_KARPOV_1400) target = "e7e5";
        else target = "e7e5";
    } else if (game->moveCount == 3) {
        if (style == BOT_KARPOV_1400) target = "g8f6";
        else target = "b8c6";
    }

    if (target) {
        for (int i = 0; i < count; i++) {
            char uci[8];
            move_to_uci(legal[i], uci);
            if (strcmp(uci, target) == 0) {
                *outMove = legal[i];
                return true;
            }
        }
    }
    return false;
}
