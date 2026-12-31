#include "modes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const ChessPuzzle kPuzzles[] = {
    {1,  650, MOTIF_BACK_RANK, SIDE_WHITE, "6k1/5ppp/8/8/8/8/8/3R2K1 w - - 0 1", "d1d8", "Back-rank rook mate", "GOTHAM"},
    {2,  750, MOTIF_FORK,      SIDE_BLACK, "4k3/8/8/3N4/8/8/4R3/4K3 b - - 0 1", "d5c2", "Fork king + rook", "TAL"},
    {3,  850, MOTIF_PIN,       SIDE_WHITE, "4k3/4r3/8/8/8/8/4B3/4K3 w - - 0 1", "e2h5", "Pin defender to king", "KARPOV"},
    {4,  950, MOTIF_DISCOVERY, SIDE_BLACK, "6k1/5ppp/8/4b3/8/8/4R3/4K3 b - - 0 1", "e5c3", "Discovered check", "TAL"},
    {5, 1050, MOTIF_SKEWER,    SIDE_WHITE, "6k1/8/8/8/8/8/1Q6/7K w - - 0 1", "b2g7", "Skewer along diagonal", "GOTHAM"},
    {6, 1150, MOTIF_SACRIFICE, SIDE_BLACK, "6k1/5ppp/8/8/8/2B5/8/6K1 b - - 0 1", "c3h2", "Greek-gift attack", "TAL"},
    {7, 1250, MOTIF_ENDGAME,   SIDE_WHITE, "8/8/4k3/8/4P3/8/8/4K3 w - - 0 1", "e4e5", "Push with opposition", "KARPOV"},
    {8, 1350, MOTIF_MATE1,     SIDE_BLACK, "7k/5Rpp/8/8/8/8/8/6K1 b - - 0 1", "f7f1", "Corridor checkmate", "GOTHAM"}
};
static const int kPuzzleCount = (int)(sizeof(kPuzzles) / sizeof(kPuzzles[0]));

static ChessPuzzle sCustomPuzzles[32];
static int sCustomCount = 0;
static int sRushAccumMs = 0;

static const char *kStudyLines[4][4] = {
    {"e2e4", "e7e5", "g1f3", "b8c6"},
    {"d2d4", "d7d5", "c2c4", "e7e6"},
    {"e2e4", "c7c5", "g1f3", "d7d6"},
    {"e2e4", "e7e5", "f1c4", "g8f6"}
};

static void move_to_uci(ChessMove m, char out[8]) {
    out[0] = (char)('a' + (m.from % 8));
    out[1] = (char)('1' + (m.from / 8));
    out[2] = (char)('a' + (m.to % 8));
    out[3] = (char)('1' + (m.to / 8));
    out[4] = '\0';
}

static const ChessPuzzle *puzzle_pool(int *count) {
    if (sCustomCount > 0) {
        *count = sCustomCount;
        return sCustomPuzzles;
    }
    *count = kPuzzleCount;
    return kPuzzles;
}

static bool was_recent(const ModeState *m, int id) {
    for (int i = 0; i < 6; i++) {
        if (m->recentPuzzleIds[i] == id) return true;
    }
    return false;
}

static void record_recent(ModeState *m, int id) {
    m->recentPuzzleIds[m->recentCursor % 6] = id;
    m->recentCursor = (m->recentCursor + 1) % 6;
}

static void select_next_puzzle(ModeState *m, ChessState *game) {
    int count = 0;
    const ChessPuzzle *pool = puzzle_pool(&count);
    if (count <= 0) return;

    int targetRating = m->rushActive ? (650 + m->rushScore * 65) : m->puzzleRating;
    int band = m->rushActive ? 350 : 180;
    int chosen = -1;

    for (int attempt = 0; attempt < 24; attempt++) {
        int idx = rand() % count;
        int diff = abs(pool[idx].rating - targetRating);
        if (diff <= band && !was_recent(m, pool[idx].id)) {
            chosen = idx;
            break;
        }
    }
    if (chosen < 0) chosen = rand() % count;

    m->activePuzzleIdx = chosen;
    record_recent(m, pool[chosen].id);

    if (!Chess_LoadFEN(game, pool[chosen].fen)) {
        Chess_Init(game);
        game->sideToMove = pool[chosen].sideToMove;
    }
}

void Modes_Init(ModeState *m) {
    memset(m, 0, sizeof(*m));
    m->puzzleRating = 800;
    m->rushTimerSec = 180;
    m->studyTotalSteps = 4;
    strcpy(m->lastBlindSan, "None");
    Modes_LoadCustomPuzzles(m, "sdmc:/3ds/magician_boa/puzzles.txt");
}

bool Modes_LoadCustomPuzzles(ModeState *m, const char *path) {
    (void)m;
    FILE *f = fopen(path, "r");
    if (!f) return false;

    char line[256];
    int loaded = 0;
    while (loaded < 32 && fgets(line, sizeof(line), f)) {
        int rating = 800, motif = 0, side = SIDE_WHITE;
        char uci[8] = {0}, fen[96] = {0}, hint[48] = {0};
        if (sscanf(line, "%d|%d|%d|%7[^|]|%95[^|]|%47[^\n]",
                   &rating, &motif, &side, uci, fen, hint) >= 4) {
            ChessPuzzle *p = &sCustomPuzzles[loaded];
            p->id = 1000 + loaded;
            p->rating = rating;
            p->motif = (PuzzleMotif)(motif % 8);
            p->sideToMove = side;
            snprintf(p->bestUci, sizeof(p->bestUci), "%s", uci);
            snprintf(p->fen, sizeof(p->fen), "%s", fen[0] ? fen : "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
            snprintf(p->hint, sizeof(p->hint), "%s", hint[0] ? hint : "Custom tactic");
            p->styleTag = "SD";
            loaded++;
        }
    }
    fclose(f);
    if (loaded > 0) sCustomCount = loaded;
    return loaded > 0;
}

void Modes_Enter(ModeState *m, UIMode mode, ChessState *game) {
    m->boardHidden = false;
    if (mode == MODE_PUZZLES) {
        m->rushActive = true;
        m->rushScore = 0;
        m->rushTimerSec = 180;
        sRushAccumMs = 0;
        select_next_puzzle(m, game);
    } else if (mode == MODE_STUDY) {
        m->rushActive = false;
        m->studyStep = 0;
        m->studyCompleted = false;
        Chess_Init(game);
    } else if (mode == MODE_BLIND) {
        m->rushActive = false;
        m->boardHidden = true;
    } else {
        m->rushActive = false;
    }
}

void Modes_Tick(ModeState *m, int elapsedMs) {
    if (!m || !m->rushActive || elapsedMs <= 0) return;
    sRushAccumMs += elapsedMs;
    while (sRushAccumMs >= 1000 && m->rushTimerSec > 0) {
        sRushAccumMs -= 1000;
        m->rushTimerSec--;
    }
    if (m->rushTimerSec <= 0) {
        m->rushTimerSec = 0;
        m->rushActive = false;
        if (m->rushScore > m->rushBest) m->rushBest = m->rushScore;
    }
}

bool Modes_CheckPuzzleMove(ModeState *m, ChessMove move, ChessState *game) {
    const ChessPuzzle *p = Modes_GetPuzzle(m);
    if (!p) return false;

    char uci[8];
    move_to_uci(move, uci);
    bool correct = (strcmp(uci, p->bestUci) == 0);

    if (correct) {
        m->puzzleStreak++;
        m->puzzleRating += 12 + (m->puzzleStreak * 2);
        if (m->rushActive) {
            m->rushScore++;
            m->rushTimerSec += 5;
            if (m->rushScore > m->rushBest) m->rushBest = m->rushScore;
        }
        select_next_puzzle(m, game);
    } else {
        m->puzzleStreak = 0;
        m->puzzleRating = (m->puzzleRating > 420) ? (m->puzzleRating - 10) : 400;
        if (m->rushActive) m->rushTimerSec = (m->rushTimerSec > 10) ? (m->rushTimerSec - 10) : 0;
    }
    return correct;
}

bool Modes_CheckStudyMove(ModeState *m, ChessMove move, const ChessState *game) {
    (void)game;
    if (!m || m->studyCompleted) return false;
    const char *expected = kStudyLines[m->studyIndex % 4][m->studyStep % 4];
    char uci[8];
    move_to_uci(move, uci);
    if (strcmp(uci, expected) == 0) {
        m->studyStep++;
        if (m->studyStep >= m->studyTotalSteps) m->studyCompleted = true;
        return true;
    }
    return false;
}

void Modes_RevealBlind(ModeState *m) {
    if (!m) return;
    m->boardHidden = false;
    m->blindReveals++;
    m->blindPoints = (m->blindPoints > 0) ? (m->blindPoints - 1) : 0;
}

const char *Modes_BlindRank(int points) {
    if (points >= 40) return "GM";
    if (points >= 25) return "MASTER";
    if (points >= 15) return "GOLD";
    if (points >= 6)  return "SILVER";
    return "BRONZE";
}

const ChessPuzzle *Modes_GetPuzzle(const ModeState *m) {
    int count = 0;
    const ChessPuzzle *pool = puzzle_pool(&count);
    if (count <= 0) return NULL;
    return &pool[m->activePuzzleIdx % count];
}

const char *Modes_MotifName(PuzzleMotif motif) {
    switch (motif) {
        case MOTIF_MATE1:     return "MATE-1";
        case MOTIF_FORK:      return "FORK";
        case MOTIF_PIN:       return "PIN";
        case MOTIF_SKEWER:    return "SKEWER";
        case MOTIF_DISCOVERY: return "DISCOVERY";
        case MOTIF_BACK_RANK: return "BACK-RANK";
        case MOTIF_ENDGAME:   return "ENDGAME";
        case MOTIF_SACRIFICE: return "SACRIFICE";
        default:              return "TACTIC";
    }
}

bool Modes_PickBotOpeningMove(BotId bot, const ChessState *game, ChessMove *outMove) {
    if (!game || !outMove || game->moveCount >= 6) return false;
    const char *pref = NULL;
    if (game->moveCount == 0 && game->sideToMove == SIDE_WHITE) {
        pref = (bot == BOT_KARPOV_1400) ? "d2d4" : "e2e4";
    } else if (game->moveCount == 1 && game->sideToMove == SIDE_BLACK) {
        pref = (bot == BOT_TAL_1100) ? "c7c5" : "e7e5";
    }
    if (!pref) return false;

    ChessMove moves[256];
    int n = Chess_GenerateLegal(game, moves, 256);
    for (int i = 0; i < n; i++) {
        char uci[8];
        move_to_uci(moves[i], uci);
        if (strcmp(uci, pref) == 0) {
            *outMove = moves[i];
            return true;
        }
    }
    return false;
}
