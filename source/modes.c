#include "modes.h"
#include <stdio.h>
#include <string.h>

static const ChessPuzzle kPuzzles[4] = {
    {
        "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 2 3",
        "f3g5",
        "Tal warp: aim at f7"
    },
    {
        "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4",
        "h5f7",
        "Queen check on f7"
    },
    {
        "6k1/5ppp/8/8/8/8/5PPP/4R1K1 w - - 0 1",
        "e1e8",
        "Back-rank invasion"
    },
    {
        "r2qkb1r/ppp2ppp/2n5/3pP1B1/3P4/2N5/PPP2PPP/R2QKBNR b KQkq - 0 6",
        "f7f6",
        "Challenge the bishop"
    }
};

static const char *kStudyLines[4][6] = {
    { "e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "" },
    { "e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "" },
    { "d2d4", "g8f6", "c1f4", "e7e6", "e2e3", "" },
    { "e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "" }
};

static void move_to_uci(ChessMove m, char out[8]) {
    out[0] = (char)('a' + (m.from % 8));
    out[1] = (char)('1' + (m.from / 8));
    out[2] = (char)('a' + (m.to % 8));
    out[3] = (char)('1' + (m.to / 8));
    if (m.promo >= 2 && m.promo <= 5) {
        char p = 'q';
        if (m.promo == 2) p = 'n';
        else if (m.promo == 3) p = 'b';
        else if (m.promo == 4) p = 'r';
        out[4] = p;
        out[5] = '\0';
    } else {
        out[4] = '\0';
    }
}

void Clock_Init(ClockState *c, int baseSec, int incrementSec) {
    if (!c) return;
    c->whiteMs = baseSec * 1000;
    c->blackMs = baseSec * 1000;
    c->incrementSec = incrementSec;
}

void Clock_OnMove(ClockState *c, int sideJustMoved) {
    if (!c) return;
    int incMs = c->incrementSec * 1000;
    if (sideJustMoved == SIDE_WHITE) c->whiteMs += incMs;
    else c->blackMs += incMs;
}

void Modes_Init(ModeState *m) {
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->rushTimerSec = 180;
    m->boardHidden = false;
    strcpy(m->lastBlindSan, "-");
}

void Modes_Enter(ModeState *m, UIMode mode, ChessState *game) {
    if (!m) return;
    if (mode == MODE_PUZZLES) {
        m->rushTimerSec = 180;
        m->rushScore = 0;
        m->puzzleStreak = 0;
        m->puzzleIndex = 0;
        if (game) Chess_LoadFEN(game, kPuzzles[0].fen);
        m->boardHidden = false;
    } else if (mode == MODE_STUDY) {
        m->studyPly = 0;
        m->studyCompleted = false;
        if (game) Chess_Init(game);
        m->boardHidden = false;
    } else if (mode == MODE_BLIND) {
        m->boardHidden = true;
    } else {
        m->boardHidden = false;
    }
}

void Modes_Tick(ModeState *m, int elapsedMs) {
    if (!m || elapsedMs <= 0) return;
    static int accumMs = 0;
    accumMs += elapsedMs;
    if (accumMs >= 1000) {
        accumMs -= 1000;
        if (m->rushTimerSec > 0) m->rushTimerSec--;
    }
}

const ChessPuzzle *Modes_GetPuzzle(const ModeState *m) {
    if (!m) return &kPuzzles[0];
    return &kPuzzles[m->puzzleIndex % 4];
}

bool Modes_CheckPuzzleMove(ModeState *m, ChessMove move, ChessState *game) {
    if (!m || !game) return false;
    const ChessPuzzle *p = Modes_GetPuzzle(m);
    char uci[8];
    move_to_uci(move, uci);

    if (strncmp(uci, p->bestUci, 4) == 0 && Chess_ApplyMoveEx(game, &move, move.promo)) {
        m->puzzleStreak++;
        m->rushScore += 1 + (m->puzzleStreak / 3);
        if (m->rushScore > m->rushBest) m->rushBest = m->rushScore;
        m->puzzleIndex = (m->puzzleIndex + 1) % 4;
        Chess_LoadFEN(game, kPuzzles[m->puzzleIndex].fen);
        return true;
    }

    m->puzzleStreak = 0;
    m->rushTimerSec = (m->rushTimerSec > 10) ? (m->rushTimerSec - 10) : 0;
    return false;
}

bool Modes_CheckStudyMove(ModeState *m, ChessMove move, ChessState *game) {
    if (!m || !game || m->studyCompleted) return false;
    const char *expected = kStudyLines[m->studyLine % 4][m->studyPly];
    if (!expected || expected[0] == '\0') {
        m->studyCompleted = true;
        return true;
    }
    char uci[8];
    move_to_uci(move, uci);
    if (strcmp(uci, expected) == 0) {
        m->studyPly++;
        if (kStudyLines[m->studyLine % 4][m->studyPly][0] == '\0') {
            m->studyCompleted = true;
        }
        return true;
    }
    return false;
}

void Modes_RevealBlind(ModeState *m) {
    if (!m) return;
    m->boardHidden = false;
    if (m->blindPoints > 0) m->blindPoints--;
}

const char *Modes_BlindRank(int points) {
    if (points >= 40) return "GRANDMASTER";
    if (points >= 25) return "LINKHUB ACE";
    if (points >= 12) return "COMET SCOUT";
    return "CADET";
}
